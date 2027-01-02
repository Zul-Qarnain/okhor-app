# Changelog

## [0.7.0] — 2027-01-02

**System keyboard is the headline again.** The Blood `pkg/ui`
window is demoted to a secondary settings/typing-test window;
the OS input-method engines (Linux IBus, Windows TSF, macOS
IMK, Android IME, iOS extension) are the product. Behaviour
now matches OpenBangla Keyboard key-for-key where noted in
`docs/SYSTEM-KEYBOARD-BEHAVIOUR.md` (the full spec).

- **Linux IBus engine aligned with OpenBangla:** preedit is the
  selected candidate, auxiliary/preview text is the raw typed
  code, horizontal 10-per-page lookup table with 1–9 labels
  positioned by IBus at the cursor; Space commits the selected
  candidate and passes through; Arrows/Tab move the selection;
  Ctrl/Alt chords commit then pass through; focus-out finishes
  the session without committing; key-release events ignored;
  Ctrl+Backspace deletes a word (previously unreachable behind
  the Ctrl rejection). `EngineCore` gains `aux`/`selected`
  results and a selection cursor.
- **One-command registration:** new `linux/register-ibus.sh`
  adds `('ibus','okhor')` to GNOME input sources (idempotent,
  `--remove` supported), restarts IBus and verifies
  `ibus list-engine` shows okhor (top-bar অ while active).
  Wired into the tarball `./install.sh`,
  `linux/install-linux.sh`, and the AppImage
  `--install-ibus` helper; shipped in the .deb
  (`/usr/share/okhor/register-ibus.sh`) and Arch package
  (`/usr/bin/okhor-register-ibus`). Component gains
  `<symbol>অ</symbol>`.
- **IBus shell startup fixes (found by the first live-daemon
  test — the engine had never actually run under a daemon):**
  factory must exist before the bus name is requested (else
  the daemon calls a nonexistent Factory object); engine
  instances need connection + object-path (else
  `ibusfactory.c:276` assertion abort); plain `IBus.Factory`
  + `create-engine` signal instead of a Python subclass;
  `IBus.PropList` for properties; correct gi names
  (`KEY_BackSpace`, `hide_auxiliary_text`,
  `append_attribute`, `candidate-clicked` signal,
  string-or-int `keyval_to_unicode`).
- **Docs/download page lead with the system keyboard:** README
  and `docs/index.html` open with per-OS install/switch steps;
  every "GUI app (headline)" claim removed (README, GUI help
  text, `packaging/linux/README.txt`, installer messages).
- **Release guards:** `linux/tests/test_release_guards.py`
  pins the v0.6.0 Arch (`libxkbcommon`, never bare
  `xkbcommon`) and Android (`setup-gradle` + explicit
  `working-directory: android`, never the deprecated
  gradle-build-action) fixes and cross-file version equality.
  (Both fixes landed in 0.6.1; this keeps them landed.)

Engine dependency unchanged (blood-okhor v0.5.1).

## [0.6.1] — 2027-01-02

Release fix for v0.6.0 (run 53260842050: linux/windows/macos/
appimage succeeded, arch + android failed, and the
all-or-nothing release gate skipped the release job —
zero assets published despite four good artifacts). No
app/engine feature change.

- **Arch (`xkbcommon` → `libxkbcommon`):** the container
  `pacman -Syu` line and both PKGBUILD `depends` lists named
  `xkbcommon`, which is not an Arch package (`error: target
  not found: xkbcommon`). The package is `libxkbcommon`
  (extra repo; provides `libxkbcommon.so`). Fixed in
  `release.yml` + `ci.yml`, `packaging/arch/PKGBUILD` (+
  `.SRCINFO`, kept in sync), `packaging/linux/PKGBUILD`,
  and the Arch README. `pkgver` → 0.6.1 (`.SRCINFO`
  `source=…#tag=v0.6.1`).
- **Android (Gradle ran in the repo root):**
  `gradle/gradle-build-action@v3` is deprecated/replaced
  and silently ignored its `working-directory: android`
  input, so Gradle ran at the checkout root and failed
  with "Directory '.../okhor-app' does not contain a
  Gradle build" (no `settings.gradle*` there; the project
  lives in `android/`). Replaced with
  `gradle/actions/setup-gradle@v3` (`gradle-version: 8.7`)
  plus an explicit `run: gradle testDebugUnitTest
  assembleDebug` step with `working-directory: android`,
  in both `release.yml` and `ci.yml`. All steps before it
  (SDK packages, `blood pkg fetch`, NDK locate, ARM64
  cdylib build) already succeeded in the failed run.
- **Release job hardened (never zero-asset again):** the
  gate is now `always() && contains(needs.*.result,
  'success')` plus the four core jobs (linux, windows,
  macos, appimage) required — arch/android failures no
  longer skip the release. Whatever artifacts succeeded
  are downloaded and attached (APK rename is conditional,
  checksums hash only present files, optional globs use
  `fail_on_unmatched_files: false`), and a new assert step
  fails the release unless every required core asset
  (Linux tarball+.deb with `okhor-gui` inside, Windows
  zip, macOS zip, AppImage) is present in `dist/`.
- Version bumped to 0.6.1 everywhere current-version
  (`package.blood`, `src/state.blood`, Info.plist,
  `okhor.xml`, Android versionName/code 8, iOS
  marketing/build 8, packaging defaults, PKGBUILDs +
  `.SRCINFO`, README/download page links). Engine dep
  unchanged at v0.5.1; `package.lock` untouched (no dep
  edge changed).

## [0.6.0] — 2027-01-02

**ALL Okhor app code is now Blood.** The desktop GUI is
rebuilt on Blood's first-party `pkg/ui` (native GPU
windows); the Qt6/C++/Kotlin/Swift GUI shells are removed.
The C ABI bridge (`src/bridge.blood`) now serves ONLY the
OS IME registration shims (IBus/TSF/InputMethodKit/
Android/iOS glue) — all logic lives in Blood
(`src/state.blood`, `src/gui.blood`).

- **Blood GUI (`okhor-gui`, headline):** new
  `src/gui.blood` (`okhorapp.gui.main`, the package entry)
  on `pkg/ui`: compose field with live Bangla composition
  and candidate buttons, layout switcher (Avro Phonetic +
  five fixed layouts), Bijoy toggle, dark/light theme
  (dark default), copy/export to `okhor-output.txt`,
  clear input/output, committed-output pane, status line.
  Pure state gained `app_sync_field` (whole-text field
  sync: suffix append or rebuild, trailing space
  commits+learns, fresh trailing digit 1–6 picks) with
  unit tests; GUI draw/on covered headless by
  `ui.FakeShell` tests. Scene sized explicitly (512 nodes
  via `Window.run_with` — the window declares far more
  live nodes than `ui.run`'s default 64).
- **Qt/C++ GUI shells removed:** Linux Qt6 app
  (`gui/src/*.cpp`, CMake), Windows `okhor-tray.exe`
  (`windows/src/okhor_tray.cpp`), macOS Swift menu-bar
  extra + Settings window (`SettingsWindow.swift`). Only
  `gui/okhor-gui.desktop`/`.svg` assets remain. **No tray/
  top-bar in v0.6.0:** `pkg/ui` 0.0.27 has no
  system-tray/status-item API (documented limit; window
  only on every OS).
- **Terminal program renamed demo-only:**
  `okhor-terminal-demo` (`pkg/tui`, entry `okhorapp.main`
  unchanged) — no longer the headline binary in any
  artifact.
- **Packaging:** Linux tarball/.deb, Arch, AppImage,
  Windows zip and macOS zip now ship the Blood GUI binary
  (`okhor-gui` / `okhor-gui.exe`). Linux tarball/deb bundle
  `libwgpu_native.so` next to the binary (`patchelf`
  `$ORIGIN/lib` rpath when available; AppRun exports
  `usr/lib` on `LD_LIBRARY_PATH`); deb `Depends` drops
  `libqt6widgets6` for the Vulkan/Wayland/XCB/xkbcommon/
  HarfBuzz/fontconfig/FreeType runtime set. Arch PKGBUILD
  (pkgver 0.6.0, `.SRCINFO` regenerated by hand to match)
  builds GUI + demo, depends on the GUI runtime libs.
- **CI:** Linux jobs install clang + Wayland/XCB/xkbcommon/
  FreeType/HarfBuzz/Fontconfig dev packages, mesa lavapipe,
  Xvfb and the official **wgpu-native v29.0.1.1** release
  into `/usr/local` (Blood's sandbox refuses `BLOOD_CC`
  wrapper `-I` outside a package root — verified locally;
  `/usr/local` is the path the ui FFI link searches), build
  GUI + demo, and smoke a real headless GPU render
  (`--headless-render` under Xvfb/lavapipe). Windows CI
  builds `okhor-gui.exe` (D3D12), macOS CI builds
  `okhor-gui` (Metal); Arch container installs wgpu the
  same way before makepkg. Qt/CMake GUI steps deleted.
- Version bumped to 0.6.0 everywhere current-version
  (`package.blood`, `src/state.blood`, Info.plist,
  `okhor.xml`, Android versionName/code 7, iOS
  marketing/build 7, packaging defaults, README/download
  page). Engine dep unchanged at v0.5.1 (already
  published); `package.lock` regenerated for the `ui` dep.

## [0.5.1] — 2027-01-02

Release fix for v0.5.0 (run 53232445633: every job failed, no
assets attached). No app/engine feature change — the fixes are
the lockfile, CI SDK setup, release gating, and versioning:

- **package.lock regenerated** against the published engine
  v0.5.1 (`blood pkg update okhor`): the committed lock still
  pinned engine v0.5.0 (`5a7406f`) while `package.blood` pins
  tag `v0.5.1`, so `blood pkg fetch` aborted in every job with
  "package.lock: `okhor` exceeds its package.blood edge: the
  ref pin" (the engine tag was recreated at `24b489b` on
  GitHub after the lock was written). The lock now pins
  `refs/tags/v0.5.1` = `24b489b2c674…`. This single stale pin
  was also the Arch job's `build()` failure (makepkg aborts
  when `blood pkg fetch` exits nonzero).
- **Android SDK setup fixed** (`release.yml` + `ci.yml`):
  `android-actions/setup-android@v3` was given nonexistent
  inputs (`android-sdk`/`ndk`/`cmake`), which were ignored, so
  the action installed its default packages
  `tools platform-tools` — legacy `tools` no longer exists in
  the SDK repository ("Failed to find package 'tools'"). The
  workflow now passes the action's real inputs: pinned stable
  cmdline-tools (`12266719` = 16.0), licenses accepted, and
  exactly the packages the Gradle build needs
  (`platform-tools platforms;android-34 build-tools;34.0.0
  ndk;27.0.12077973 cmake;3.22.1`).
- **Release job hardened:** Android is now required (was
  silently optional), and a new assert step fails the release
  if any expected asset glob is empty or `okhor-gui` is missing
  from the Linux tarball — GUI/AppImage/Arch/Android artifacts
  must attach or the release does not publish.
- **Arch PKGBUILD:** `pkgver` 0.5.1 (+ `.SRCINFO` regenerated
  to match) and a `build()` guard that fails with a clear
  message when the Blood toolchain is not on PATH.
- Version bumped to 0.5.1 everywhere current-version
  (`package.blood`, `src/state.blood`, Info.plist, `okhor.xml`,
  Android `versionName`/code 6, iOS marketing/build 6, GUI,
  packaging defaults, README/download page links).

## [0.5.0] — 2027-01-02

Everything lands in one release: the real GUI app, Arch +
AppImage packaging, the mobile keyboards, and the
capital-typing quality fix on engine v0.5.1. History was
rebuilt linear on v0.3.0 (no merge commits) so the publish
script can replay it; trees are identical to the branch
results (mobile v0.4.0, GUI, Arch/AppImage, quality).

- **GUI app (headline):** Linux `okhor-gui` (Qt6 tray icon,
  settings window with live typing test/candidate popup,
  OpenBangla-style top bar, learned-dictionary view),
  Windows `okhor-tray.exe`, macOS menu-bar extra + Settings
  window. The terminal program remains as
  `okhor-terminal (demo)`.
- **Arch Linux:** `okhor-app-0.5.0-1-x86_64.pkg.tar.zst`
  (`packaging/arch/`, AUR-ready; Blood itself is installed
  from the official Blood release until it reaches Arch
  repos). **AppImage:** `Okhor-x86_64.AppImage`
  (`packaging/appimage/`) — first run offers the per-user
  IBus install, as an AppImage cannot register a system
  keyboard by itself.
- **Mobile (since 0.4.0, now on the linear mainline):**
  Android APK (debug-signed, ARM64) and the iOS keyboard
  extension source build (no IPA — needs a paid Apple
  Developer membership; explained honestly on the download
  page).
- **Quality:** engine v0.5.1 resolves sentence-case/all-caps
  typing through the dictionary, so "Amar nam Mohammad
  Shihab Hossain" commits as
  "আমার নাম মোহাম্মদ শিহাব হোসাইন" instead of case-garbled
  output; the bridge never splits a UTF-8 codepoint when
  truncating. App engine dep bumped to `v0.5.1` — publish
  order: push `blood-okhor` v0.5.1 first, then this repo.
- Download page buttons: Linux tarball/.deb/Arch/AppImage,
  Windows, macOS, Android APK, iOS source note. Version
  bumped to 0.5.0 everywhere (`package.blood`,
  `src/state.blood`, Info.plist, `okhor.xml`, Android/iOS,
  GUI, packaging defaults, docs).

## [0.4.1] — 2027-01-01

Quality fix (engine v0.5.1): sentence-case and all-caps typing
no longer commits garbage. The Arch/KDE typing test
"Amar nam Mohammad Shihab Hossain" produced
"আমার নামে মহাম্ম্দ ষিহাব হস্সাইন" with a tofu-like glyph
before capitalised words; the engine now resolves case
variants through its dictionary (see blood-okhor CHANGELOG
0.5.1) and commits "আমার নাম মোহাম্মদ শিহাব হোসাইন" with the
correct candidate top-1 in any case pattern.

- Engine dep bumped to v0.5.1 (`package.blood`); refresh
  `package.lock` with `blood pkg update okhor` once the
  engine tag is pushed (the bundled `bridge/libokhor.so`
  in dev trees is rebuilt from v0.5.1 by
  `linux/install-linux.sh`).
- Bridge `copy_out` (src/bridge.blood) never splits a UTF-8
  codepoint when truncating to a caller buffer, so a small
  shell buffer cannot yield U+FFFD replacement glyphs.
- Tests: capitalised-name regression cases in
  `tests/state_tests.blood` and `linux/tests/test_engine.py`.

## [0.4.0] — 2027-01-01

Mobile keyboards: Okhor comes to Android as a downloadable
APK, and gains an iOS keyboard extension (source build —
no IPA yet, honestly). Desktop shells, engine and terminal
app are unchanged.

- Android (`android/`, merged from Mistral Vibe's
  `android-keyboard` branch, based on v0.2.1): Kotlin IME
  service, QWERTY board, candidate bar, layout switch,
  grapheme-safe backspace. The real engine runs natively —
  Blood `android-arm64` cdylib + a small JNI wrapper over
  the same C ABI — with a labelled, intentionally small
  Kotlin fallback transliterator when the native library
  cannot load (basics only, not the full dictionary; see
  `ANDROID-REPORT.md` for the recorded limits).
  - CI: new `android` job (JDK 17, SDK 34, NDK
    27.0.12077973, Blood ARM64 build, `testDebugUnitTest
    assembleDebug`, APK artifact). Conflicts with the
    v0.3.0 workflows resolved in favour of the v0.3.0
    packaging scripts + SHA256SUMS.
  - Release: `okhor-android-arm64-v0.4.0.apk` attached.
    It is a **debug-signed** build — no release keystore
    secrets are configured, so there is no signed-release
    job to fail. Android should be optional in the release
    aggregate until a keystore exists.
- iOS (`ios/`): containing app + `UIInputViewController`
  keyboard extension (QWERTY, candidate bar, marked-text
  composition, six-layout cycle). XcodeGen `project.yml`
  (generated `.xcodeproj` is gitignored). The engine is
  statically linked via the Blood C ABI — Blood 0.0.27
  supports `aarch64-apple-ios` and
  `aarch64-apple-ios-simulator` (proven here by its
  "no iOS SDK found" errors on this Linux VPS) — behind
  an `OkhorEngine` protocol, so a future pure-Swift engine
  can swap in without touching the view controller; until
  then a labelled literal-QWERTY fallback covers a failed
  native start.
  - CI: new `ios` job on `macos-latest` — Blood simulator
    staticlib + XcodeGen + `xcodebuild` simulator build,
    no signing.
  - **No IPA is published and none is attached to
    releases:** iOS distribution signing needs a paid
    Apple Developer membership. `ios/README.md` and the
    download page say this plainly; a Mac can build from
    source today.
- Download page (`docs/index.html`): Android card with a
  working `.apk` button (links the `v0.4.0` asset), iOS
  card with the honest no-IPA note, Android + iOS install
  steps; all links bumped to v0.4.0.
- Version bumped to 0.4.0 in `package.blood`,
  `src/state.blood`, `macos/Info.plist`, `linux/okhor.xml`,
  `android/app/build.gradle.kts` (versionCode 4), and the
  packaging defaults.

## [0.3.0] — 2027-01-01

Okhor becomes a downloadable app: on each `v*` tag,
`release.yml` now attaches self-contained per-OS artifacts
people can install without building anything, and a
download page (`docs/index.html`, GitHub Pages) links
straight to them. Plus the Windows CI post-build failure
is fixed.

- Windows CI fix (`windows/CMakeLists.txt`, `ci.yml`,
  `release.yml`): CI passed
  `-DOKHOR_BRIDGE_DLL=$PWD/bridge/okhor-bridge.dll` under
  PowerShell, which does not expand `$PWD/...` like bash —
  CMake received the literal `$PWD/bridge/okhor-bridge`
  path (and a stray `.dll` argument) and the post-build
  copy failed (`No such file or directory`, run
  53142922368). CMake now defaults the bridge DLL to
  `../bridge/okhor-bridge.dll` beside the repo root (with
  a clear FATAL_ERROR if missing) and CI just omits the
  `-D` flag.
- Release artifacts (`packaging/`, assembled by scripts CI
  and local dry-runs share):
  - Linux: `okhor-linux-x86_64-v0.3.0.tar.gz` (IBus engine
    + libokhor.so + per-user `install.sh`/`uninstall.sh` +
    terminal app + README) and
    `okhor-linux-x86_64_0.3.0_amd64.deb` (system-wide
    `/usr/share/okhor` + IBus component, `dpkg` maintainer
    scripts restart IBus).
  - Windows: `okhor-windows-x86_64-v0.3.0.zip`
    (okhor-tip.dll + okhor-bridge.dll + register/unregister
    scripts + README).
  - macOS: `okhor-macos-v0.3.0.zip` (OkhorInputMethod.app +
    `install.sh`/`uninstall.sh` + README).
  - `SHA256SUMS.txt` is generated and attached too.
- Download page: `docs/index.html` (single file, dark by
  default with a light toggle, GitHub-Pages ready) —
  hero, per-OS download buttons pointing at the latest
  GitHub release assets, numbered install steps per OS
  with screenshot placeholders describing each screen, a
  tiny labelled typing sample, features and FAQ.
- README: download table with direct per-OS links at the
  top; Windows build snippet updated to the flag-free
  CMake invocation.
- `register-okhor.cmd` now fails with a clear message if
  either DLL is missing next to the script.
- Version bumped to 0.3.0 in `package.blood`,
  `src/state.blood`, `linux/okhor.xml`, `macos/Info.plist`.

## [0.2.2] — 2027-01-01

Second CI fix release: the Windows (MSVC) and macOS (swiftc)
jobs still failed to compile the v0.2.1 shells while Linux
was green (CI run 53142922368). No behaviour change, no
feature removal — only corrections to names/signatures that
do not exist in the real SDKs.

- Windows TSF (`windows/src/okhor_tsf.cpp`): the
  `ITfCandidateListUIElement::GetUpdatedFlags` bits in
  `msctf.h` are `TF_CLUIE_COUNT`, `TF_CLUIE_SELECTION`,
  `TF_CLUIE_STRING`, `TF_CLUIE_PAGEINDEX`,
  `TF_CLUIE_CURRENTPAGE` and `TF_CLUIE_DOCUMENTMGR` — there
  is no `*CHANGED` suffix in the Windows SDK (MSVC:
  C2065 undeclared identifier). Renamed all uses.
- macOS IMK (`macos/Sources/OkhorInputController.swift`):
  - `IMKInputController`'s designated initializer is
    `init(server:delegate:client:)` with the client typed
    `Any!` (`init!(server: IMKServer!, delegate: Any!, client: Any!)`
    in the SDK), so typing it `IMKTextInput!` failed to
    override. Changed to `Any!`.
  - `IMKCandidatePanelType` is a plain `Int` typealias with
    `kIMK*` constants, not a Swift enum: scrolling grid is
    `kIMKScrollingGridCandidatePanel`, not `.scrollingGrid`.
  - `IMKCandidates.updateCandidates()` was renamed to
    `update()` (Swift 3+).
  - `IMKCandidatesLocationHint` likewise has no `.below`
    case; the below hint is `kIMKLocateCandidatesBelowHint`.

## [0.2.1] — 2026-12-31

CI fix release: the Windows (MSVC) and macOS (swiftc) jobs
failed to compile the v0.2.0 system-keyboard shells while
Linux was green. No behaviour change.

- Windows TSF (`windows/src/okhor_tsf.cpp`): `WINBOOL` does
  not exist in MSVC headers — use `BOOL` (the type the SDK
  declares for `ITfUIElement::Show`/`IsShown` and the
  `ITfKeyEventSink` methods). The candidate element now
  implements the real `ITfCandidateListUIElement` from
  `msctf.h` — `GetUpdatedFlags`, `GetDocumentMgr`,
  `GetCount`, `GetSelection`, `GetString`, `GetPageIndex`,
  `SetPageIndex`, `GetCurrentPage` (with `TF_CLUIE_*`
  change flags and paging) — replacing invented method
  names/signatures that left the class abstract under MSVC.
- macOS IMK (`macos/Sources/OkhorInputController.swift`):
  use the real `IMKCandidates` API — created in the
  designated `init(server:delegate:client:)` with
  `IMKCandidates(server:panelType:)`, data supplied via
  the controller's `candidates(_:)` data source plus
  `setCandidateData`/`updateCandidates`, shown with
  `show(.below)` and dismissed with `hide()`. Drop the
  non-existent `IMKCandidatesOwner` protocol, `kIMK*`
  style constants and invented setters; `candidateSelected`
  and `commitComposition` gain `override`, and `handle`
  takes the `Any!` client the superclass declares and
  casts it to `IMKTextInput`.

## [0.2.0] — 2026-12-31

Okhor becomes a real system keyboard: the same engine now
types Bangla into every app on Linux, Windows and macOS,
behind one C ABI bridge. The v0.1.0 terminal app is
unchanged and still green.

- Engine bridge (`src/bridge.blood`): the okhor engine
  session API exposed as a stable C ABI (`@export`,
  `std.hot` shared boxes, UTF-8 slices) — session
  new/feed/backspace/backspace-word/commit/candidates/
  layout/learn/userdict export+import/free, plus
  `okhor_abi_version`. Builds as cdylib and staticlib;
  proven by `bridge/test/bridge_test.c` (`ami` → আমি,
  commit learns `bhalo`→ভালো, bad handles return −1).
  Note: the bridge commits the chosen candidate before
  learning it, because learning first re-ranks the
  candidate list and would shift digit-pick indices.
- Linux: IBus engine (`linux/`) — Python engine shell over
  the bridge (`okhor_engine.py` core + `okhor_ibus.py`),
  preedit + candidate lookup table, Space/Enter commit+
  learn, 1–9 picks, layout property cycling all six
  layouts, per-user TSV userdict persistence, component
  XML (`okhor.xml`) and `install-linux.sh` (+`--uninstall`).
  Headless unit tests drive the real bridge (7 tests);
  not yet run under a live ibus-daemon (unavailable on
  the build VPS).
- Windows: TSF text input processor in C++
  (`windows/src/okhor_tsf.cpp`, CMake): COM registration,
  `ITfTextInputProcessor`/`ITfKeyEventSink` composition,
  digit picks, Ctrl+Alt+T layout cycle, candidate list UI
  element (MSVC builds), `register-okhor.cmd`/
  `unregister-okhor.cmd`, bridge loaded dynamically.
  Cross-compiled with MinGW on the VPS (exports verified);
  not yet run on Windows. Blood's windows-x64 cdylib
  cannot link on the Linux VPS (no MSVC/UCRT libs) — the
  `windows-latest` CI job builds it natively.
- macOS: InputMethodKit app in Swift (`macos/Sources/`):
  `IMKInputController` with marked text + `IMKCandidates`
  window, Ctrl+Option+T layout cycle, `dlopen` bridge,
  Xcode-free `build-macos.sh` (swiftc) and
  `install-macos.sh` (~/Library/Input Methods). Built by
  the `macos-latest` CI job; not yet run on a Mac (no
  swiftc/Mach-O toolchain on the VPS).
- CI: three-OS matrix (Linux runs check/lint/test, binary
  smoke, bridge C test, engine tests; Windows builds the
  TSF DLL; macOS builds the .app) and a tag-triggered
  release workflow attaching per-OS zips.

Honest status: Linux shell verified headless only;
Windows/macOS shells are compile-proven (MinGW cross /
CI), not runtime-proven on their OSes. See README
"Status per OS".

## [0.1.0] — 2026-12-31

First release: a Bangla typing app on Blood's first-party
`pkg/tui`, over the Okhor engine v0.5.0 (git dep
`github:Zul-Qarnain/blood-okhor@v0.5.0`).

- Live Avro Phonetic composition through the engine session
  API, with a ranked candidate bar (click or keys 1–6).
- Space/Enter commits and learns typed→committed pairs into
  a user dictionary persisted as TSV (`okhor-userdict.tsv`,
  `$OKHOR_USERDICT` override), reloaded at startup.
- Layout switcher: Avro Phonetic + Probhat, National, Munir
  Optima, Avro Easy, Bornona (chips or Ctrl+T).
- Committed-output area; Ctrl+Y / Copy chip exports to
  `okhor-output.txt` (no text-clipboard API in
  `pkg/ui.desktop`; see README "Clipboard").
- Bijoy output/copy toggle (Ctrl+B, `unicode_to_bijoy`),
  dark-default theme with light toggle (Ctrl+G).
- Grapheme-safe Backspace, word Backspace (Ctrl+Backspace /
  Ctrl+W), Ctrl+U clear input, paste support.
- Status line: app/engine versions, 213,849-word dictionary
  count, learned count, active layout.
- `--help` / `--version` handled before the UI opens.
- Headless verification: `blood check`, `blood lint` (0),
  11 unit tests (state logic + `tui.TestApp` draw/key tests),
  binary build, and a real-pty smoke run on the build VPS.

Why `pkg/tui` and not the native-window `pkg/ui`: on the
verification VPS `pkg/ui` builds but cannot run (no
wgpu-native v29 renderer — binaries exit 2; no display,
no Bengali font). See README "Why a terminal UI" for the
exact evidence. The pure state layer (`src/state.blood`)
is front-end agnostic for a future `pkg/ui` shell.
