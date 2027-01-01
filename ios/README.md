# Okhor for iOS

A real iOS keyboard extension (`UIInputViewController`) for
Bangla: QWERTY board, live marked-text composition, candidate
bar, Space/Enter/candidate-tap commit + learn, layout button
cycling all six layouts. Plus the containing app iOS requires
for a custom keyboard (a SwiftUI explainer screen).

## Engine: native via the Blood C ABI bridge

Blood 0.0.27 supports iOS targets — `--target
aarch64-apple-ios` and `--target aarch64-apple-ios-simulator`
are accepted (on this Linux VPS they fail only with "no
iphoneos SDK found", i.e. recognition works, SDK is absent).
So the keyboard statically links the real engine:

```sh
sh ios/build-bridge.sh simulator   # or: device
```

builds `ios/lib/libokhor_ios.a` (staticlib) and refreshes
`bridge/okhor_abi.h`, which `Keyboard/OkhorBridge.h` imports
as the Swift bridging header. `Keyboard/OkhorEngine.swift`
wraps the C ABI behind an `OkhorEngine` protocol
(`NativeOkhorEngine`); the view controller only talks to
that protocol. Swap-in structure: if a future Blood drops an
iOS target, implement the same protocol in pure Swift (the
Android shell's Kotlin fallback is the model) and change
`makeOkhorEngine()` — no view-controller changes needed.
Today, when the native engine cannot start, the factory
falls back to an honest literal-QWERTY `LiteralEngine`
(labelled in the status line) instead of faking Avro.

## Build (XcodeGen project, no signing needed for simulator)

```sh
blood pkg fetch
sh ios/build-bridge.sh simulator
brew install xcodegen        # macOS only
cd ios && xcodegen generate
xcodebuild -project ios/Okhor.xcodeproj -scheme OkhorApp \
  -destination 'generic/platform=iOS Simulator' \
  CODE_SIGNING_ALLOWED=NO build
```

CI (`.github/workflows/ci.yml`, `ios` job on `macos-latest`)
does exactly this on every push: Blood simulator staticlib +
XcodeGen + `xcodebuild` simulator build, no signing. That
proves it compiles/links; it has not run on a device or in
the simulator UI yet.

## Honest limits — no IPA without Apple Developer

**There is no downloadable IPA and none is attached to
releases.** Installing a custom keyboard on iOS requires a
signed app + extension; sideloading a signed build outside
the App Store needs a paid Apple Developer Program
membership ($99/year) for a provisioning profile (free
"Personal Team" signing expires in 7 days and can't be
distributed). Until that exists, iOS users must build from
source on a Mac with Xcode (steps above) — the download page
says the same.

Other limits:

- Learned words persist in the extension's own container.
  Sharing the dictionary with the containing app needs an
  App Group entitlement, which needs provisioning (paid
  program) — iOS may purge extension-only storage.
- "Allow Full Access" is **not** needed and should stay
  off: no network, no clipboard access, fully on-device.
- No emoji / dictation / hardware-keyboard special paths;
  the 🌐 globe switches keyboards as usual.
- Simulator build is compile-proof only (CI); no
  on-device validation yet. Bangla rendering is iOS's job
  (it ships Bengali fonts by default).

Enable: host app instructions, or Settings → General →
Keyboard → Keyboards → Add New Keyboard… → Okhor Bangla.
