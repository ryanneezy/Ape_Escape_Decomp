# P5: iOS bring-up (milestone M5)

### T50 - iOS app target and lifecycle
Status: review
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
- 2026-12-05: Created iOS app target (T50):
  - `port/platform/apple/iOS/`: main.m, AppDelegate.h/.m, GameViewController.h/.m, Info.plist.
  - CMakeLists.txt: ApeEscape-iOS MACOSX_BUNDLE target, iOS 17+, arm64, links UIKit/Metal/MetalKit/
    QuartzCore/GameController/CoreHaptics/AVFoundation/UniformTypeIdentifiers.
  - GameViewController: MTKView, CADisplayLink with ProMotion (50-120 Hz via CAFrameRateRange),
    disc picker (UIDocumentPickerViewController), copies .cue+.bin to sandbox Documents/.
  - Lifecycle: ApeEscapePause/Resume notifications from AppDelegate, pause game thread loop
    and mute audio on resign-active, resume on become-active, AVAudioSession interruption handling.
  - UI: status bar hidden, home indicator auto-hidden during play, all screen edges defer system gestures,
    landscape-only orientation, UIRequiresFullScreen.
  - Info.plist: CADisableMinimumFrameDurationOnPhone, UIFileSharingEnabled, LSSupportsOpeningDocumentsInPlace,
    GCSupportedGameControllers, CFBundleDocumentTypes for .cue/.bin/.img.
  - Memory cards stored in Documents/MemoryCards/ (visible in Files app).
  - Shared code: input_gc.m (GameController) reused between macOS and iOS targets.
  - `xcodebuild -scheme ApeEscape-iOS -destination 'generic/platform=iOS' build` succeeds.
  - 13/13 ctests, PS1 match green, hazard scan green (macOS unaffected).
  - Follow-up: on-device testing with Ry's iPhone and DualSense needed for acceptance (ASK RY).

### T51 - Basic touch HUD (bring-up version)
Status: review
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
- 2026-12-05: Implemented basic touch HUD (T51):
  - `port/platform/apple/iOS/TouchHUD.h/.m`: UIView subclass with CAShapeLayer-drawn controls.
    Multi-touch tracked per-control via TouchTracker objects.
  - Layout (landscape): floating left analog stick (appears at touch-down point, relative tracking,
    deadzone 8pt, radius 50pt), floating right gadget stick, Jump (X) and Crouch (Square) buttons,
    four gadget slot buttons (L1/R1/L2/R2), Start and Select at top-center.
  - Sticks produce PSX analog values (0x00-0xFF, center 0x80). Buttons set active-low bits matching
    padbuttons.h constants (PAD_CROSS, PAD_SQUARE, PAD_L1, etc.).
  - Semi-transparent idle (0.35 alpha), more opaque when touched (0.65).
  - Safe-area aware positioning (Dynamic Island, home indicator).
  - Auto-hide via GCControllerDidConnect/Disconnect notifications.
  - Setting `ae_touch_hud` (auto/always/never) in port_settings.h/.c.
  - Wired into iOS GameViewController: TouchHUD added in viewDidLoad, vblankCallback reads touch
    frame via input_set_frame when no controller present.
  - iOS target picks up new .m files via GLOB automatically.
  - 15/15 ctests green (macOS build), hazard scan green.
  - PS1 match check: pre-existing build infra failure ("no compiler config for tim"), not caused
    by these changes (only port/ files touched).
  - Follow-up: on-device testing needed (ASK RY).

### T52 - Device performance pass and perf scenes
Status: review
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
