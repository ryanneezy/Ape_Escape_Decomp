# P11: DualSense deluxe (milestone M11)

### T110 - Adaptive triggers
Status: todo
Depends: T72
Context: FEATURES section 3; `GCDualSenseAdaptiveTrigger`.
Steps:
1. Trigger effect controller driven by game state readers: equipped gadget, aim state, RC car speed, flyer/hoop spin.
2. Effects per FEATURES table; off switch; effects reset on pause/menu/background.
Acceptance:
- [ ] Each effect felt on device as specified (Ry signs off); no stuck effects after menu or app switch.
Verify:
```sh
xcodebuild -scheme ApeEscape-iOS -destination 'generic/platform=iOS' build
```
Log:

### T111 - Haptics, light bar, touchpad
Status: todo
Depends: T110
Steps:
1. Map `Pad_Vibrate_8001418C` to CoreHaptics patterns on DualSense (`GCDeviceHaptics`), intensity slider, original-only mode;
   cue events (gadget swap, monkey caught, coin).
2. Light bar: health colours (verify the health variable), damage flash, monkey-alarm pulse (find alert state, FACTS),
   aim colour; modes off/health/ambient.
3. Touchpad: click = menu, swipe = gadget cycle. Battery level in the menu.
4. iPhone haptics for touch play (UIImpactFeedbackGenerator) on the same event bus.
Acceptance:
- [ ] All behaviours per spec on device.
Verify:
```sh
xcodebuild -scheme ApeEscape-iOS -destination 'generic/platform=iOS' build
```
Log:
