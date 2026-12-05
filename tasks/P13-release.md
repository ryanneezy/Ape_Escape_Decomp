# P13: Polish and release (milestone M13)

### T130 - Full playthrough on device, vanilla and modern
Status: todo
Depends: T73, T80, T81, T92, T93, T101, T102, T111, T120, T121
Steps:
1. `docs/PLAYTHROUGH.md` complete twice on iPhone: vanilla mode and default modern settings.
2. Input matrix from TESTING section 5.
3. Perf budgets in all perf scenes at default settings; 20-minute thermal run.
Acceptance:
- [ ] Both playthroughs complete; no open crash bugs; budgets met or waived by Ry.
Verify:
```sh
grep -c "\[x\]" docs/PLAYTHROUGH.md
```
Log:

### T131 - First-run experience, accessibility, packaging
Status: todo
Depends: T130
Steps:
1. First-run flow (import, verify, controller setup, controls tutorial), empty/error states, accessibility options.
2. App icon and name that do not use Sony's artwork or trademarks as branding; about screen with credits to the
   decomp project and the user-supplied-disc notice.
3. Signing and sideload instructions in `port/platform/apple/README.md` (Xcode, AltStore); no game data in the bundle
   (a build step fails if any disc-derived file is found in the app).
Acceptance:
- [ ] Fresh install on a second device reaches gameplay with only the user's dump.
Verify:
```sh
xcodebuild -scheme ApeEscape-iOS -configuration Release -destination 'generic/platform=iOS' build
```
Log:
