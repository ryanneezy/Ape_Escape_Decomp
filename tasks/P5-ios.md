# P5: iOS bring-up (milestone M5)

### T50 - iOS app target and lifecycle
Status: todo
Depends: T22, T32, T41
Context: ARCHITECTURE section 16; FEATURES section 10.
Steps:
1. iOS target in the generated Xcode project (iOS 17+, arm64), `CAMetalLayer` view, `CADisplayLink` with
   `preferredFrameRateRange` (ProMotion up to 120 Hz; add `CADisableMinimumFrameDurationOnPhone` to Info.plist).
2. Disc import: `UIDocumentPickerViewController` + "Open in place"/copy into the sandbox; Files app visibility
   (`UIFileSharingEnabled`, `LSSupportsOpeningDocumentsInPlace`); SHA-1 verification with progress UI.
3. Lifecycle: pause at tick boundary on resign-active, auto save state hook (no-op until T91), audio session
   (category playback/ambient setting, interruptions), stop/start display link.
4. Hide home indicator / defer system gestures on screen edges during play; status bar hidden; safe-area API
   exposed to the HUD layer.
Acceptance:
- [ ] Vanilla game runs on Ry's iPhone with a DualSense for 1 hour without crashes; backgrounding and resuming
      works mid-stage.
Verify:
```sh
xcodebuild -scheme ApeEscape-iOS -destination 'generic/platform=iOS' build
```
Log:

### T51 - Basic touch HUD (bring-up version)
Status: todo
Depends: T50
Context: FEATURES section 2 (the full Modern touch UI is T72; this is the Classic bring-up layer).
Steps:
1. Metal-drawn HUD layer with multi-touch tracking: left floating stick, right "gadget stick" (classic gestures),
   jump, crouch, the four gadget slots, Start/Select.
2. Auto-hide when a controller connects.
Acceptance:
- [ ] First stage completable on touch only.
Verify:
```sh
xcodebuild -scheme ApeEscape-iOS -destination 'generic/platform=iOS' build
```
Log:

### T52 - Device performance pass and perf scenes
Status: todo
Depends: T50
Context: TESTING section 5.
Steps:
1. Create the perf-scene save states (memory-card saves now; save states once T91 lands).
2. Instrument with signposts (`os_signpost`) for tick, GPU decode, encode, GPU time; Instruments template in
   `port/platform/apple/perf.tracetemplate` or documented steps.
3. Optimise hot spots (GTE in NEON where it matters, batching, avoiding per-frame allocations).
Acceptance:
- [ ] Budgets from TESTING met at 1x and native resolution, or the gap and plan recorded.
Verify:
```sh
build/native/ape_headless --bench perf_scenes --report build/perf.json
```
Log:
