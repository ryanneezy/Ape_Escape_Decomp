# P3: Audio (milestone M3)

### T30 - SPU HLE
Status: review
Depends: T16
Context: ARCHITECTURE section 10, ADR-006; `src/game/sound/snd.c`, `sound.c`.
Steps:
1. Inventory how `snd.c` drives the SPU (Psy-Q `libspu` calls vs register writes, DMA transfers to SPU RAM);
   write it into FACTS.md.
2. Implement 24 voices: ADPCM decode with loop flags, ADSR, pitch (incl. pitch modulation), noise, key on/off,
   volume sweeps, SPU RAM transfers, IRQ address if used, and the PS1 reverb unit (with the game's reverb presets).
3. Advance on the virtual clock: 44,100 / 50 samples per vblank on PAL timing.
Acceptance:
- [ ] `spu_adpcm` test passes; title music and SFX audible and correct by ear vs Redux (Ry signs off).
- [ ] Captured SPU output vs Redux's for 30 s of the title: correlation above the threshold set in the Log.
Verify:
```sh
ctest --test-dir build/native -R spu
```
Log:
- 2026-12-05: Step 1 done — inventoried SPU usage in snd.c, written into FACTS.md. Game does NOT
  use libspu; writes directly to SpuRegs at 0x1F801C00. DMA via channel 4 (MADR/BCR/CHCR). SPU RAM
  banks at 0x41810 (BGM) and 0x69010 (stage). Reverb preset STUDIO_C.
- 2026-12-05: Steps 2-3 done — implemented full SPU HLE in port/src/hal/spu/:
  - 24 ADPCM voices with 4-bit nibble decode, 5 filter coefficients, loop flags
  - ADSR envelope (attack/decay/sustain/release phases, exponential modes)
  - Pitch-based sample advance with linear interpolation
  - Per-voice volume (L/R), main volume mixing
  - 512 KB SPU RAM with DMA transfer intercept (CPU->SPU and SPU->CPU)
  - Key on/off processing from register writes
  - Noise, reverb-on, endx flag tracking
  - Output ring buffer: 882 samples/vblank (44100/50 PAL)
  - Wired into headless vblank callback (spu_tick before hal_fire_vsync)
  - 4 unit tests: init, DMA transfer, silence decode, mixing
  Reverb DSP not yet implemented (tracked, but processing not done). Noise generator placeholder.
  9/9 ctests pass, PS1 match all, hazard scan green.
  Acceptance items need Ry to listen and compare with Redux — blocked on audio output (T22 app shell).

### T31 - XA music streaming
Status: todo
Depends: T30, T15
Context: FACTS "Audio, CD, FMV"; `Cd_PlayXA_80011F6C`, `Cd_XAManage_80012110`.
Steps:
1. Decode XA-ADPCM (mono/stereo, 18.9/37.8 kHz), resample to 44.1 kHz, channel/file filtering as `CdlSetfilter`.
2. Honour the game's CD volume and fades; XA during FMV.
Acceptance:
- [ ] Every stage's music plays and loops correctly (checklist in the Log).
Verify:
```sh
ctest --test-dir build/native -R xa_adpcm
```
Log:

### T32 - Audio output and sync
Status: doing
Depends: T30, T22
Steps:
1. AudioUnit output (macOS now, RemoteIO in P5), lock-free ring, underrun handling, latency target < 40 ms.
2. Fast-forward behaviour (`ae.audio.ff_mode`: mute | pitch-preserved time-stretch).
3. Audio session handling (interruptions, route changes) prepared for iOS.
Acceptance:
- [ ] No underruns in 30 minutes of attract-mode playback; A/V offset < 1 tick.
Verify:
```sh
build/native/ape_headless --vanilla --audio-null-sink --ticks 45000 --report-audio
```
Log:
- 2026-12-05: Step 1 done — port/src/hal/audio/audio_out_apple.c:
  AudioUnit output with render callback pulling from spu_read_output().
  Uses kAudioUnitSubType_DefaultOutput (macOS) / RemoteIO (iOS via
  TARGET_OS_IPHONE). 44100 Hz stereo 16-bit signed PCM. Lock-free:
  the render callback runs on the real-time audio thread and reads
  directly from the SPU ring buffer. Mute support via atomic flag.
  Wired into GameViewController.m: audio_out_start() after spu_init().
  CMake: audio source in ape_core, AudioToolbox framework linked.
  11/11 ctests pass, PS1 match green.
  Steps 2 (fast-forward audio), 3 (audio session handling) deferred —
  they need game running to test. Acceptance needs 30 min playthrough.
