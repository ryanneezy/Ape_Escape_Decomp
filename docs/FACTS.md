# Verified facts about the decomp

Facts the port depends on, each with evidence. Add to this file whenever a task verifies something
(file:line, a trace, a Redux measurement). Mark anything not yet re-checked by you as **(harness)**:
it was read from the code when the harness was written (December 2026, upstream commit "README: wording")
and must be re-checked if upstream changed.

## The disc and the images (harness)
- Target: Ape Escape, Europe, SCES-01564, `.bin` SHA-1 `abe619ea253b6af1ceee54d31499f0db2919915d`, LibCrypt
  protected (keep the `.sbi`). README.md.
- Images: `SCES_015.64` main EXE (1,908 functions, loads at 0x80010000), `KKIIDDZZ.BNS` (50 overlays, 2,204
  functions, loaded to the overlay slot), `MINI1.EXE` Ski Kidz Racing, `MINI2.EXE` Specter Boxing, `MINI3.EXE`
  Banana dance (never launched by the PAL game). README.md, `.github/progress/`.
- Six handwritten-asm functions remain (`tools/data/handwritten_asm.json`): two crt0 entries (main 0x800A3740,
  MINI3 0x801075F4), three COP0 debug-register / XOR-decode routines in overlay `bns.007000`
  (0x80136920 decodes 0x200 words at 0x80136B70 keyed by the BPC register), and an LZ decompressor in
  `bns.0CF000` (0x801379B0) using unpaired `lwr`/`lwl`.
- Data: about 230 data objects are still defined only in the disassembly (`extern D_...` without a C
  definition), so the native build cannot rely on C initialisers for all data. (hazard_scan.py)

## Main loop and modes (harness)
- `Game_Main_8005BDE0` (`src/game/core/main.c`): sets PAL video mode, loops over the mode table
  `D_800AFB10_modeTable` of `{handler, fileId}`; a fileId >= 0 is a KKIIDDZZ overlay read to 0x80136000 with
  `Cd_ReadFile_800112E4` + `Cd_Sync_8001256C` before the handler runs. Handlers are often literal overlay
  addresses (`(s32 (*)(void))0x80136000`, `0x801368A4`, `0x8013683C`...).
- The in-stage loop is `Game_InGame_8005BF90` (`src/game/core/ingame.c`): per tick it updates and draws in one
  pass (projectiles, enemies "ZAKO", monkeys, bosses, room grid, items, room models, effects, mechanisms,
  collision, sound loops, exits, HUD, texture animation), handles Start (pause ring) and Select (gadget screen),
  then queues the flip.

## Timing (harness)
- Vsync callback `Game_VSyncCallback_8005CF54` (`src/game/core/game.c`), every PAL vblank (50 Hz): applies a
  queued flip (`Gfx_VSyncFlip_8005DE24`), ticks the stage clock (`stageClock`, capped at 0x493DF), samples the
  sticks (`Pad_ReadSticks_8001300C`) unless a demo plays, ticks the sound driver (`Snd_Tick_8009BB70`) and
  clears the per-frame SE list.
- The flip is applied only when at least 2 vblanks passed since the previous one (`count >= 2`), and the
  game waits for a pending flip before queueing the next (`Gfx_QueueFlip_8005DF10` -> `Gfx_WaitFlip_8005DEBC`).
  So **logic ticks at 25 Hz** (PAL), with stick sampling, stage clock and sound at 50 Hz.
- `D_800B9880_vsyncFlip` is `FlipQueue { u16 vsyncCount; u16 pending; s32 drawEnv, dispEnv, ot, ot2; }`:
  pointers stored as `s32`.
- `D_800B9870_frameTime` is computed but never read.

## Rendering (harness)
- Double buffer in `D_800EC410_game.db[2]`, OT of 0x1000 entries (`ClearOTagR(buf->ot, 0x1000)`), primitive
  cursor `game.prim`; `Gfx_SwapBuffers_8005DF78` swaps. Final `DrawOTag(game.ot + 0xFFF)` happens inside the
  vsync callback.
- GTE macros are used about 1,900 times; `src/game/graphics/model.c` alone has ~720 (model projection and
  primitive emitters `Model_EmitG3/G4/F3/F4/FT3/GT3/FT4/GT4`, subdivision `Model_SubdivGT4/FT4`, env-mapping).
- OT format (T20, verified): 24-bit linked list of `u32` entries. Each entry's bits 31-24 = packet word
  count (`len`), bits 23-0 = link (low 24 bits of a PS1 KSEG0 address). `ClearOTagR` builds a reverse chain:
  `ot[0]` = terminator (0x00FFFFFF), `ot[i]` links to `ot[i-1]`. `AddPrim` splices a primitive into the chain
  by swapping links. The `P_TAG` header is 8 bytes: `{addr:24, len:8, r0, g0, b0, code}`.
- GP0 command encoding (T20, verified from `include/libgpu.h`): code byte at P_TAG offset 7. Primitives:
  POLY_F3 0x20, POLY_FT3 0x24, POLY_F4 0x28, POLY_FT4 0x2C, POLY_G3 0x30, POLY_GT3 0x34, POLY_G4 0x38,
  POLY_GT4 0x3C, LINE_F2 0x40, LINE_G2 0x50, TILE 0x60, SPRT 0x64, TILE_1 0x68, TILE_8 0x70, SPRT_8 0x74,
  TILE_16 0x78, SPRT_16 0x7C. Bit 1 = semi-transparency, bit 0 = raw texture (shade-tex).
- VRAM shadow (T20): 1024x512 pixels, 16-bit R5G5B5+mask. ClearImage/LoadImage/StoreImage/MoveImage operate
  on this buffer in `port/src/hal/gpu/vram.c`. The Metal renderer will upload dirty regions.

## Input (harness)
- Pad buttons (`include/padbuttons.h`): L2 0x1, R2 0x2, L1 0x4, R1 0x8, Triangle 0x10, Circle 0x20, Cross 0x40,
  Square 0x80, Select 0x100, L3 0x200, R3 0x400, Start 0x800, Up 0x1000, Right 0x2000, Down 0x4000, Left 0x8000.
- Sticks: read every vblank into `D_800E53E0_pad.samples[40]` ring (`head`), stored as right X, right Y,
  left X, left Y (Y inverted); non-analog pads (id != 0x73) read as centred. A `rightGesture[]` array runs
  alongside (gadget gestures).
- Jump is R1 or R2 (`player.c`, e.g. `held & (PAD_R2 | PAD_R1)`). L1/L2 are read by camera look and radar code
  (`camera.c` lines ~1038-1128). L3 and R3 are read by player code (meaning to verify).
- Camera d-pad: `Camera_ReadDpad_8004925C` (`camera_follow.c`): left/right = yaw +-0x22 per tick, up/down = eye
  height +-0x30 within limits from scratchpad; in radar view the left stick also drives it.
- Rumble: `Pad_Vibrate_8001418C(motor, power, frames)`, `Pad_StopVibrate_8001422C`.

## Demo input playback (T04, verified)
- `DemoInputRec` (`src/game/system/pad.c:37`): `{ s32 stick; u32 buttons; }` — 8 bytes per frame.
  `stick` is the 4-byte sample word written to `Pad.samples[head]` (right X, ~right Y, left X, ~left Y).
  `buttons` is raw active-low pad bytes; a record with `buttons == 0` ends the demo.
- `D_800A8B30_demoInput` (`pad.c:44`): pointer to the demo input array, initialized to 0x801A0800.
  Loaded from disc by `CdLoad_SetupDemoRoom` (`cdload.c:426`): takes 0x7800 bytes below the bump pointer
  as the room buffer and stores it in `D_800A8B30_demoInput`.
- `D_800A8B34_demoInputIdx` (`pad.c:32`): current frame index into the array, starts at 0.
- `D_800A8B38_demoPlaying` (`pad.c` / `pad.h`): nonzero while a demo is playing. Set by the title's idle
  timeout (game mode 0x24); cleared when the demo ends or is aborted.
- `Demo_NextInput_80013120` (`pad.c:223`): called each frame by `Pad_Update_80013254` while
  `D_800A8B38_demoPlaying` is set. Advances `demoInputIdx`, writes `stick` and `buttons` into the pad
  buffer, and returns:
  - `TRANSITION_DEMO_ABORT` (0x22): a real face/select/start button was pressed on a connected pad.
  - `TRANSITION_DEMO_END` (0x20): `buttons == 0` (sentinel) or index >= 0xE0F (3599 frames = ~144s at 25 Hz).
  - 0: normal, demo continues.
- For the oracle: authored demo inputs replayed on both sides (Redux and native) must produce identical
  traces. The native side feeds the same `DemoInputRec` array into the same `Demo_NextInput` code path.

## Audio, CD, FMV (harness)
- Own sequencer/driver in `src/game/sound/snd.c` (ticked at 50 Hz), game layer in `sound.c`.
- XA streaming: `Cd_PlayXA_80011F6C`, `Cd_XAManage_80012110`, `Cd_StopXA_8001231C` (`cdload.c`).
- FMV: overlay `fmv_player`, Sony's movie sample adapted to IKI (`fmv_movie.c`), using `St*` streaming.
- SPU interface (T30, verified from snd.c): the game does NOT use Psy-Q `libspu` high-level API. It writes
  directly to `SpuRegs` at `0x1F801C00` (memory-mapped I/O in the arena). `SpuVoiceRegs` is 16 bytes per
  voice (volL, volR, pitch, addr, adsr1, adsr2, adsrVol, repeatAddr). Global registers at offsets 0x180+
  (mainVol, reverbVol, keyOn/Off, noiseOn, reverbOn, endx, ctrl, xferAddr, cdVol, extVol).
- SPU DMA: `Snd_StartSpuDma_800A132C` programs DMA channel 4 (MADR at 0x1F8010C0, BCR at 0x1F8010C4,
  CHCR at 0x1F8010C8) for CPU-to-SPU transfers. 16 words per block, variable block count.
  `Snd_DmaDoneCallback_800A07E0` registered via `DMACallback(4, ...)`. SPU RAM starts at address 0x1010
  (the first 0x1010 bytes reserved; a 16-byte dummy ADPCM block at 0x1010).
- SPU sample banks: BGM bank samples DMA'd to SPU 0x41810, stage bank to SPU 0x69010 (`sound.c:99-100`).
  `Snd_OpenBank_800A1B3C` loads `SndBankHdr` headers. Reverb preset: `SPU_REV_MODE_STUDIO_C` (default).
- ADPCM format: 16-byte blocks, 28 samples per block. Byte 0: shift (low 4) + filter (high 4).
  Byte 1: flags (bit 0 = loop end, bit 1 = repeat, bit 2 = loop start). Bytes 2-15: 4-bit signed nibbles.

## Hazard census (harness, `hazard_scan.py` on upstream)
scratchpad 397, hw_register 38, fixed_ram_literal 270, ot_24bit_link 38, ptr_to_int 84, int_to_ptr 735
(regex, noisy), func_ptr_literal 28, gte_macro 1,938, inline_asm 413 (mostly the GTE macro headers),
psyq_hw_call 1,246, vsync_wait 205, extern_asm_data 230, struct_pointer_field 216, struct_fnptr_field 21.
Source size: 610 C files, ~195k lines.

## Hardware registers, interrupts, timers (T13)
- All 38 hw_register hazard sites in the main game are in `src/game/sound/snd.c` (the sound driver):
  SPU registers at `(volatile u16 *)0x1F801C00` / `(SpuRegs *)0x1F801C00` (lines 2540, 2549, 2926, 2962, 2984, 3004),
  DMA registers MADR/BCR/CHCR/DPCR (lines 2550-2554). These will be replaced wholesale by the SPU HAL (T30+).
- Additional HW register accesses in minigames: pad SIO in banana's psyq reimplementations, CD controller
  in `boot_modchip.c`. Minigame copies of snd.c have the same SPU/DMA patterns.
- Callback API: `VSyncCallback` (game.c:112, cutscene_play.c:344/496, galaxy_monkey.c:1168/1220,
  card_menu.c:610/649), `DrawSyncCallback` (game.c:113), `CdReadyCallback` (cdload.c:1214/1228/1290/1331,
  cutscene_text.c:285/304).
- Root counters: `StopRCnt(RCntCNT0..3)` at game.c:159-162 during init. No `SetRCnt`/`GetRCnt` calls.
- Event system: `OpenEvent`/`EnableEvent`/`CloseEvent` for SPU DMA completion in snd.c (lines 2556-2560,
  2616-2618). Used with `EnterCriticalSection`/`ExitCriticalSection` guards.
- Critical sections: `EnterCriticalSection`/`ExitCriticalSection` in snd.c and card_thread.c. No-ops
  natively (single-threaded game thread, no real interrupts).
- HAL implementation: `port/src/hal/hw/hal_callbacks.{h,c}` provides callback registration/firing, event
  system (slot-based, 16 slots), virtual clock (50 Hz vblank counter + hcounter). Psy-Q names wired in
  `port/src/hal/stubs/psyq_stubs.cpp`.

## State trace parity (T17)
- **PS1 addresses ≠ native offsets**: on PS1, `Game.gameMode` is at `0x800EC410 + 0x8128`.
  On native (64-bit), pointer-typed fields in `Game` and `DrawBuffer` shift all subsequent members.
  The native tracer reads fields through C struct access (`D_800EC410_game.gameMode`) instead of
  PS1 address arithmetic. Evidence: PS1 offset-based reads returned 0 for `gameMode` while the
  game had already transitioned; direct struct reads returned the correct value.
  Source: `port/src/debug/state_trace.c` field accessors.
- **Tick detection**: on native, each `rt_vsync()` call in the game thread is one game tick.
  The tick callback fires from `rt_step_vblank` after the game thread yields. This differs from
  Redux's vblank-based detection (flip-pending transition or every-2-vblanks fallback) but produces
  the same tick boundaries: each `VSync(2)` = one tick on both sides.
  Source: `port/src/runtime/gamethread.c` tick callback, `tools/harness/trace/redux_trace.lua`.
- **Boot path divergence**: the native fast boot (`#ifdef APE_NATIVE` in boot.c) skips the logo
  display wait, cutscene, and title screen. In vanilla mode, boot.c runs the full data-load and
  logo-wait sequence but cutscene/title are still skipped (cutscene code uses PS1 pointers that
  crash on 64-bit; title loops forever waiting for input). This means the native boot reaches
  gameMode 3 (title) faster than Redux. Use `trace_diff.py --align-on game.gameMode` for
  post-boot comparisons.
  Source: `src/overlays/boot/boot.c:77`, `src/overlays/cutscene/cutscene_main.c:20`.
- **Memory hashes differ**: the arena hash ranges (`main_bss_data` 0x800A5000-0x80100000,
  `overlay_slot` 0x80136000-0x80180000) cover the PSX arena, which on native is a separate
  allocation from the C globals. Game code writes to C globals at linker-assigned addresses,
  leaving the arena's copy of those bytes at their initial EXE-loaded values. The overlay_slot
  hash matches at tick 1 (before any overlay loads), but main_bss_data diverges immediately
  because the arena's BSS is zeroed differently from Redux's RAM.
  Documented divergence: not a bug, inherent to the split-memory architecture (ARCHITECTURE §2).

## VRAM readback / framebuffer copy inventory (T23)

Places the game reads VRAM back to RAM (StoreImage) or copies within VRAM (MoveImage) with a source
in the display area. These need special handling in upscaled rendering (T81+).

**StoreImage (VRAM→RAM):**
- `src/game/ui/hud.c:493` — `StoreImage(rect, src)`: Room_FadeTexSetup reads a rectangle of VRAM
  for the room-transition fade effect. Reads texture/CLUT data from the framebuffer area, then
  LoadImages faded copies at increasing fade levels. Used during stage transitions.
- `src/game/ui/pause.c:745` — `StoreImage(&rect, 0x801A8000)`: pause screen captures the current
  framebuffer so it can be shown as a static background behind the pause menu.
- `src/overlays/cutscene/cutscene_vram.c:104` — `StoreImage(&D_8013C820_savedVramRects[i], p)`:
  cutscene overlay saves up to N VRAM rectangles (CLUTs/textures that will be overwritten by cutscene
  graphics) so they can be restored when the cutscene ends.
- `src/overlays/cutscene/cutscene_text.c:108` — `StoreImage(&r, D_8013C788_savedTextClut)`:
  saves a CLUT before overwriting it with the cutscene text CLUT.
- `src/minigames/ski_kidz_racing/game/Ski_Main_801200C0.c:352,389,444,446,448` — Ski Kidz Racing
  saves palette data (w.pal0-6) from VRAM before modifying them.
- `src/minigames/banana/psyq/LoadImage_80108B18.c:14` — `StoreImage_80108B78`: Banana minigame's
  local Psy-Q reimplementation of StoreImage.

**MoveImage (VRAM→VRAM, source may be display area):**
- `src/overlays/cutscene/cutscene_play.c:408` — `MoveImage(&src, 0, otherBuf.y)`: copies the
  current display buffer to the other buffer in the double-buffer pair (screen capture for
  still-frame cutscene backgrounds).
- `src/game/graphics/tim.c:274` — `MoveImage(&rect, p->x2, p->y2)`: TIM texture loading copies
  a rectangle within VRAM. Source is typically not the display area (texture page to texture page).
- `src/minigames/ski_kidz_racing/game/Ski_RenderTextToVram_801011A0.c:25` — MoveImage copies
  rendered text glyphs from one VRAM location to another.
- `src/minigames/ski_kidz_racing/game/Ski_InitMenuBackground_80104C60.c:126`,
  `Ski_PlayMenuBGM_8010A094.c:46` — Ski Kidz copies textures within VRAM.

**Upscaling impact:** The pause-screen capture (hud.c), room-fade capture (hud.c), and cutscene
buffer copy (cutscene_play.c) read from the display area. At higher resolution these need to
either: (a) readback and downscale the high-res render, or (b) keep a 1x shadow framebuffer
for readback and upscale only for final presentation.

## Widescreen culling site inventory (T80)

Screen-bounds culling sites that need widening under `APE_NATIVE` for widescreen aspect ratios.
Constants are PS1 screen coordinates (320x240 display, 0x180=384 / 0x100=256 with margin).

### Room grid drawing (room_area.c)
- `src/game/rooms/room_area.c:599` — X cull: `mn > 0x180` (384). Quad bounding-box X max. Repeated at :678, :819.
- `src/game/rooms/room_area.c:624` — Y cull: `mn > 0x100` (256). Quad bounding-box Y max. Repeated at :703, :844.
- These 6 sites (3 X, 3 Y) are the room-grid tile culling: they reject quads entirely off-screen. The X bound needs widening for widescreen.

### Model drawing (model.c)
- `src/game/graphics/model.c:1597` — X cull: `mx < 0 || mn > 0x180`. Face bounding-box. Repeated at :1774, :2547.
- `src/game/graphics/model.c:1615` — Y cull: `mx < 0 || mn > 0x100`. Face bounding-box. Repeated at :1796, :2569.
- `src/game/graphics/model.c:1626` — OTZ < 0: depth cull.
- `src/game/graphics/model.c:1630` — Fog cull: `s->otz - s->fogStart > 0x100` (256). Fog distance threshold.
- 6 screen-bounds sites (3 X, 3 Y), plus 2 depth sites.

### Object/enemy visibility (zako.c)
- `src/game/enemies/zako.c:587` — `Obj_IsOffscreen_80051430`: X in `[-100-margin, 0x1E4+margin]` (484), Y in `[-100-margin, 0x164+margin]` (356). `margin` is 500 when `wide` flag is set.
- Used by all enemy types via `Zako_Tick_80051890` (line 612).
- offscreenFarZ vars at :114-115 control depth culling (lines 580-584).

### Monkey visibility (monkey.c)
- `src/game/monkeys/monkey.c:2919` — Distance cull: XZ distance >= 0x1771 (6001) from camera.
- `src/game/monkeys/monkey.c:2939` — `Monkey_IsOffscreen_80039404`: X in `[-0x32, 0x1E4]` ([-50, 484]), Y in `[-0x19, 0x11A)` ([-25, 282]).

### Camera follow (camera_follow.c)
- `src/game/camera/camera_follow.c:669` — screenY > 0xE0 (224): camera adjust when player near bottom.
- `src/game/camera/camera_follow.c:750` — screenY < 0x20/0x30 (32/48): camera adjust when player near top.
- These Y comparisons affect camera logic, not culling. Leave unchanged for widescreen (Y aspect unchanged).

### Summary
- **X screen bounds to widen**: room_area.c (3 sites, 0x180→ws_screen_width*1.2), model.c (3 sites, 0x180→same), zako.c (1 site, 0x1E4→wider), monkey.c (1 site, 0x1E4→wider).
- **Y screen bounds**: unchanged (aspect ratio only widens horizontally).
- **Depth/fog**: ae_draw_distance setting can extend fog start and Z limits.
- **HUD positions**: hud.c (cookie icons, gadget slots, radar, analog display), countdown.c, pause.c — need re-anchoring to safe-area edges.

## Open questions (move to a section above once answered)
- Exact roles of L1, L2, L3, R3 and the face buttons (gadget slots: select vs use).
- Whether PAL movement constants were scaled for 25 Hz (T61).
- What the `bns.007000` protection routines guard and what happens if they fail.
- Where the monkey "alert" state lives (for the DualSense light bar and the tracker).
- Whether MINI3 (Banana dance) runs to completion when launched from the PAL game.
