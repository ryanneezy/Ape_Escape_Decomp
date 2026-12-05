# P3: Audio (milestone M3)

### T30 - SPU HLE
Status: todo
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
Status: todo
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
