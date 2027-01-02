# Okhor App — অক্ষর

Okhor is a **real system keyboard** for Bangla: type English
(Avro Phonetic by default — also Probhat, National, Munir
Optima, Avro Easy, Bornona layouts) and read live Bangla
composition with ranked candidates, in **every app**, on
**Linux (IBus), Windows (TSF), macOS (InputMethodKit),
Android (IME service) and iOS (keyboard extension,
source build — see `ios/README.md`)**.

**The headline product is the system keyboard** (v0.7.0): install it
once per OS (table below), switch to **Okhor Bangla** (Linux:
Super+Space, top bar shows **অ**; Windows: Win+Space), and type
English in *any* app — browser, editor, chat — Bangla appears there,
with the candidate popup at the cursor. Per-OS install steps are in
the download table and [`docs/index.html`](docs/index.html); the full
OpenBangla/Avro behaviour Okhor matches is specified in
[`docs/SYSTEM-KEYBOARD-BEHAVIOUR.md`](docs/SYSTEM-KEYBOARD-BEHAVIOUR.md).

**Settings window (secondary, ALL Blood):** every desktop download also
includes the `okhor-gui` window built on Blood's first-party `pkg/ui`
(native GPU windows — wgpu/Vulkan on Linux, D3D12 on Windows, Metal on
macOS): compose/typing-test field with live Bangla composition and
candidate buttons, layout switcher (Avro Phonetic + five fixed
layouts), Bijoy toggle, dark/light theme (dark first), copy/export,
clear-input/output, committed-output pane and status line — see
[`src/gui.blood`](src/gui.blood) and [`gui/`](gui/README.md). It is a
settings/test window only — **not** the keyboard; typing in it does
not type into other apps. The v0.5.x Qt6/C++ tray shells (Linux
`okhor-gui`, Windows `okhor-tray.exe`, macOS menu-bar extra) are
**removed**; `pkg/ui` has no tray/status-item API yet, so the top-bar
**অ** indicator on Linux comes from IBus/GNOME (engine icon +
`('ibus','okhor')` input source), not from this window. Mock-up
screenshots are on the [download page](https://zul-qarnain.github.io/okhor-app/#gui).

All platform shells drive one shared engine — the
[Okhor engine](https://github.com/Zul-Qarnain/blood-okhor)
v0.5.1 — through a small C ABI implemented in
[`src/bridge.blood`](src/bridge.blood) (`bridge/okhor_abi.h`):
session new/feed/backspace/commit/candidates/layout/learn,
UTF-8 in and out. Since v0.6.0 the bridge serves **only** the
OS IME registration shims (IBus/TSF/InputMethodKit/Android/iOS
glue); all app logic is Blood (`src/state.blood` +
`src/gui.blood`). The terminal program (`pkg/tui`) remains as
**okhor-terminal-demo** for servers/SSH and machines without a
GPU window — a demo surface, not the headline app.

## ⬇ Download & install (no building needed)

**Website:** <https://zul-qarnain.github.io/okhor-app/> ·
**Latest release:** <https://github.com/Zul-Qarnain/okhor-app/releases/latest>

| Your system | Download | Install |
| --- | --- | --- |
| 🐧 Linux | [tar.gz](https://github.com/Zul-Qarnain/okhor-app/releases/latest/download/okhor-linux-x86_64-v0.7.0.tar.gz) · [.deb](https://github.com/Zul-Qarnain/okhor-app/releases/latest/download/okhor-linux-x86_64_0.7.0_amd64.deb) | Extract, run `./install.sh` (tarball) — registers the IBus component, adds `('ibus','okhor')` to GNOME input sources, restarts IBus and verifies `ibus list-engine` — or `sudo apt install ./okhor-*.deb` then `sh /usr/share/okhor/register-ibus.sh`; switch with Super+Space, top bar shows **অ** |
| 🐧 Arch Linux | [.pkg.tar.zst](https://github.com/Zul-Qarnain/okhor-app/releases/latest/download/okhor-app-0.7.0-1-x86_64.pkg.tar.zst) | `sudo pacman -U ./okhor-app-*.pkg.tar.zst` (AUR-ready files in `packaging/arch/`), then one command as your user: `okhor-register-ibus` |
| 🐧 Any distro (AppImage) | [Okhor-x86_64.AppImage](https://github.com/Zul-Qarnain/okhor-app/releases/latest/download/Okhor-x86_64.AppImage) | Run it; first run offers the per-user IBus install (an AppImage cannot register a system keyboard — see `packaging/appimage/README.md`) |
| 🪟 Windows | [.zip](https://github.com/Zul-Qarnain/okhor-app/releases/latest/download/okhor-windows-x86_64-v0.7.0.zip) | Extract, run `register-okhor.cmd` in an elevated Command Prompt, then add **Okhor Bangla** under Language & region (switch with Win+Space) |
| 🍎 macOS | [.zip](https://github.com/Zul-Qarnain/okhor-app/releases/latest/download/okhor-macos-v0.7.0.zip) | Extract, run `sh install.sh`, then add **Okhor Bangla** in System Settings → Keyboard → Input Sources |
| 🤖 Android | [.apk](https://github.com/Zul-Qarnain/okhor-app/releases/latest/download/okhor-android-arm64-v0.7.0.apk) | Sideload the APK (Android 9+, ARM64), then enable **Okhor Bangla** in Settings → Languages & input → On-screen keyboard. Debug-signed build for now |
| 🍎 iOS | — no IPA — | **No download yet, honestly:** iOS keyboards need a signed build and distribution signing needs a paid Apple Developer membership. Build from source on a Mac — see `ios/README.md` |

Each download is self-contained (engine + installer + README
inside) — see `packaging/README.md` for how artifacts are
assembled, and verify any file against `SHA256SUMS.txt` on
the [release page](https://github.com/Zul-Qarnain/okhor-app/releases).
Step-by-step instructions with screenshots are on the
download page (source: [`docs/index.html`](docs/index.html)).

Prefer building from source? Needs Blood 0.0.27 + your OS
toolchain (Python 3 on Linux, MSVC/CMake on Windows, swiftc
on macOS) — details under each OS below.

### Linux (IBus)

```sh
blood pkg fetch
blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so
linux/install-linux.sh          # --uninstall removes it
ibus restart                     # install script does this if ibus exists
```

Then launch the GUI app — **“Okhor Bangla Keyboard”** in your app list (or
`okhor-gui`): the Blood `pkg/ui` window with compose field, live composition +
candidates, layout switcher, Bijoy toggle, theme (dark default), export and
learned-dictionary status. Build it from source (needs clang 19+, Wayland/XCB/
xkbcommon/FreeType/HarfBuzz/Fontconfig dev packages, a Vulkan driver and
wgpu-native v29 — CI installs all of these and renders a headless frame; see
`gui/README.md`):

```sh
blood build okhorapp.gui.main -o okhor-gui
./okhor-gui --version
xvfb-run -a ./okhor-gui --headless-render /tmp/okhor.png --frames 2   # GPU smoke
```

Then add the input method: **GNOME Settings → Keyboard →
Input Sources → + → Bangla → Okhor Bangla** (or your desktop's
IBus settings, engine `okhor`).

**Arch package:** `sudo pacman -U okhor-app-0.7.0-1-x86_64.pkg.tar.zst`
from the release page, or build the AUR-ready files in
`packaging/arch/` (`makepkg -si` there; needs Blood 0.0.27 +
clang/lld — see `packaging/arch/README.md`). Installs the same
`/usr/share/okhor` engine + system IBus component as the
`.deb`, plus `/usr/bin/okhor-gui` (Blood GUI) and the `/usr/share/okhor/okhor-terminal-demo` demo.

**AppImage:** `Okhor-x86_64.AppImage` bundles the Blood GUI
app (plus the terminal demo) and engine files. It cannot register a system keyboard by
itself, so first run offers a per-user install to
`~/.local/share/okhor` (+ `~/.local/share/ibus/component`),
or run `./Okhor-x86_64.AppImage --install-ibus` any time.
Needs IBus + python-gobject already on the host. Needs IBus + python3-gi at
runtime (standard on GNOME/KDE desktops). Keys: letters type
and compose as preedit with a candidate table; **Space/Enter**
commit + learn the top candidate; **1–9** pick a candidate;
**Backspace** edits; **Esc** cancels. Switch layout from the
IBus panel's Okhor layout property (cycles all six layouts).
Learned pairs persist to `~/.local/share/okhor/userdict.tsv`.

### Windows (TSF)

Build the bridge DLL, then the TIP with CMake/MSVC:

```powershell
blood pkg fetch
blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/okhor-bridge.dll
cmake -S windows -B build-win   :: bridge DLL defaults to ..\bridge\okhor-bridge.dll (see windows/CMakeLists.txt)
cmake --build build-win --config Release
```

Elevated prompt, from `windows/` (register script copies the
DLLs to `%ProgramFiles%\Okhor` and runs `regsvr32`):

```bat
register-okhor.cmd      :: unregister-okhor.cmd removes it
```

Then add **Bangla → Okhor Bangla** (Settings → Time &
language → Language & region) and switch with the language
bar / `Win+Space`. Keys mirror Linux; **Ctrl+Alt+T** cycles
layout. Learned pairs persist to `%LOCALAPPDATA%\Okhor\userdict.tsv`.
The TIP dynamically loads `okhor-bridge.dll` from beside
`okhor-tip.dll`, so keep the two together. The Windows zip also
includes **`okhor-gui.exe`**, the Blood `pkg/ui` GUI (D3D12;
`blood build okhorapp.gui.main -o okhor-gui.exe`). The old C++
`okhor-tray.exe` is removed in v0.6.0.

### macOS (InputMethodKit)

```sh
blood pkg fetch
blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.dylib
macos/build-macos.sh bridge/libokhor.dylib   # swiftc, no Xcode needed
macos/install-macos.sh                        # -> ~/Library/Input Methods
```

The IMK bundle is now a minimal registration shim (layout
menu on the input method; the Swift menu-bar extra / Settings
window are removed in v0.6.0). The settings GUI is the Blood
`pkg/ui` binary **`okhor-gui`** (Metal) shipped in the same
zip: `blood build okhorapp.gui.main -o okhor-gui`.

Add **Okhor Bangla** in System Settings → Keyboard → Input
Sources (+ → Bangla). Keys mirror the other platforms;
**Ctrl+Option+T** cycles layout; candidates appear in the
IMK candidate window. If it doesn't appear, log out/in.

### Android (IME service)

```sh
blood pkg fetch
mkdir -p android/app/src/main/jniLibs/arm64-v8a
blood build . --target android-arm64 --emit cdylib \
  --emit-header bridge/okhor_abi.h \
  -o android/app/src/main/jniLibs/arm64-v8a/libokhor.so
gradle -p android testDebugUnitTest assembleDebug
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```

Enable **Okhor Bangla** in Settings → Languages & input →
On-screen keyboard. ARM64 only, Android 9+. If the native
library cannot load, a small labelled Kotlin fallback
transliterators kicks in (`Kotlin fallback` in the status
row) — it covers basics only, not the full dictionary; see
`ANDROID-REPORT.md`.

### iOS (keyboard extension, source build)

```sh
blood pkg fetch
sh ios/build-bridge.sh simulator   # or: device
brew install xcodegen              # macOS
cd ios && xcodegen generate
xcodebuild -project ios/Okhor.xcodeproj -scheme OkhorApp \
  -destination 'generic/platform=iOS Simulator' \
  CODE_SIGNING_ALLOWED=NO build
```

No IPA is published: distribution signing needs a paid
Apple Developer membership — see `ios/README.md` for the
honest details and limits.

### Terminal demo — okhor-terminal-demo (demo only)

```sh
blood pkg fetch
blood run okhorapp.main
# or: blood build okhorapp.main -o okhor-terminal-demo && ./okhor-terminal-demo
```

Type English, Space commits + learns, 1–6 pick, Ctrl+T layout,
Ctrl+B Bijoy output, Ctrl+G theme, Ctrl+Y export to
`okhor-output.txt`, Ctrl+C quit. `--help`/`--version` work
without opening the UI. Learned pairs persist to
`$OKHOR_USERDICT` (default `okhor-userdict.tsv`).

## Status per OS (honest)

| Shell | Built | Tested here | Not yet verified |
| --- | --- | --- | --- |
| Engine bridge (C ABI) | Linux `.so` + static lib | ✅ C test: `ami`→আমি, commit learns, bad handle −1 | Windows/macOS bridge builds run only in CI |
| Linux IBus | engine + component + installer | ✅ headless engine-core unit tests; installer run to a temp prefix; component XML valid | ⚠️ **not run under `ibus-daemon`** (none on the build VPS); needs a real desktop run |
| Windows TSF | ✅ cross-compiled (MinGW) here; MSVC in CI | ✅ DLL exports verified (`DllRegisterServer` etc.) | ⚠️ **not run on Windows**; candidate-window branch compiles only under MSVC (GitHub Actions) |
| macOS IMK | swiftc in CI (`macos-latest`) | ❌ no swiftc/Mach-O toolchain on the Linux VPS | ⚠️ **not run on macOS**; build proved only by CI |
| Android IME | Gradle + Blood ARM64 cdylib in CI (`android` job) | JVM unit tests in CI; ❌ no device/emulator here | ⚠️ **not run on a device**; debug-signed release APK (no keystore configured yet); Kotlin fallback is basics-only |
| iOS extension | XcodeGen + Blood iOS staticlib + xcodebuild simulator in CI (`ios` job) | ❌ no macOS/Xcode on the Linux VPS | ⚠️ compile/link proved by CI only; **no IPA** without a paid Apple Developer membership |
| Terminal demo (`okhor-terminal-demo`, pkg/tui) | ✅ | ✅ `blood check/lint/test` green, binary smoke | demo only — the GUI is a secondary settings window since v0.7.0 |
| Desktop GUI (`okhor-gui`, Blood pkg/ui) | ✅ Linux here + CI (wgpu v29); Windows/macOS in CI | ✅ `blood test` FakeShell tests; real headless GPU render (`--headless-render`, lavapipe) on this VPS; Linux tarball/deb contents verified with bundled wgpu lib | ⚠️ not yet clicked through on a real KDE/GNOME/Windows/Mac desktop; Bangla glyphs need a Bengali font reachable by the host font stack (tofu on this VPS's DejaVu-only default) |
| Windows TSF shim + `okhor-gui.exe` | CI (MSVC) | ❌ no Windows here | ⚠️ compile/link proved by CI only; tray exe removed in v0.6.0 |
| macOS IMK shim + `okhor-gui` | CI (swiftc + Blood/Metal) | ❌ no macOS toolchain here | ⚠️ CI compile only; Swift settings window removed in v0.6.0 |

## Fonts

Bangla rendering is your OS/apps' job: install a Bengali
font (Noto Sans Bengali, Hind Siliguri, Baloo Da 2 — usually
present by default). Without one you get boxes/tofu even
though the committed text bytes are correct Unicode.

## Development

```sh
blood check . && blood lint . && blood test .     # terminal app + bridge types
blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so
gcc -o /tmp/bridge_test bridge/test/bridge_test.c -Lbridge -lokhor \
    -Wl,-rpath,$PWD/bridge -pthread && /tmp/bridge_test
python3 linux/tests/test_engine.py                # IBus engine core, headless
x86_64-w64-mingw32-g++ -std=c++17 -shared windows/src/okhor_tsf.cpp \
    -o /tmp/okhor-tip.dll -lshlwapi -lole32 -loleaut32 -luuid   # Windows shell cross-check
```

CI (`.github/workflows/ci.yml`) runs all of the above plus
the Windows/MSVC and macOS/swiftc builds on their native
runners. Architecture notes and limits: see
`SYSTEM-KEYBOARD-REPORT.md` in the release bundle / repo
history, and `bridge/okhor_abi.h` for the ABI contract.

Files the shells write: per-user learned dictionary (Android: the app's private storage; iOS: the extension's own container — see `ios/README.md`)
(Linux `~/.local/share/okhor/userdict.tsv`, Windows
`%LOCALAPPDATA%\Okhor\userdict.tsv`, macOS
`~/Library/Application Support/Okhor/userdict.tsv`) and, for
the terminal app only, `okhor-userdict.tsv` /
`okhor-output.txt` in the working directory.

## Honest limits (v0.7.0)

- **Top-bar/tray indicator is the OS IME's, not the window's:**
  Blood `pkg/ui` (0.0.27) has no system-tray/status-item API,
  no Linux screen-reader support and no Wayland IME, so the
  secondary settings window is a regular window on every OS
  (the v0.5.x Qt tray / Windows tray / macOS menu-bar extra
  are gone). The Linux top-bar **অ** is GNOME's IBus panel
  showing the Okhor engine icon while Okhor is the active
  input source (installed by `register-ibus.sh`). Linux GUI
  needs the wgpu-native v29
  renderer + Vulkan driver; release tarballs/debs bundle
  `libwgpu_native.so`, and without it the window exits 2
  while `--help`/`--version` still work. Bangla glyphs need
  a Bengali font in the host fontconfig fallback chain.

- Number keys 1–9 pick candidates while composing, so a word
  cannot *start* with those digits (the usual IME trade-off).
- Linux: verified headless against a real `ibus-daemon` (engine
  registration + simulated key events through an IBus input
  context — see `docs/SYSTEM-KEYBOARD-BEHAVIOUR.md`); not yet
  clicked through in a live GNOME/KDE session with a human.
- Windows: candidate list window is MSVC-build-only code
  (MinGW headers lack `ITfCandidateListUIElement`; the
  fallback is composition + digit picks) and nothing has run
  on Windows yet.
- macOS: code-complete and CI-built, not yet run on a Mac.
- Android: ARM64 only, debug-signed APK (a stable release
  keystore is not configured yet), not yet run on a device;
  the Kotlin fallback transliterator is intentionally small
  and does not match the full engine/dictionary.
- iOS: CI simulator build only, not run on a device, and
  **no IPA download** — needs a paid Apple Developer
  membership for distribution signing.
- No layout-file import in the shells yet (engine supports
  it; shells expose the six fixed layouts).

## License

MIT for the app/shell code (`LICENSE`). The Okhor engine is
a fetched dependency with its own licenses for code and
data (see `NOTICE` and the engine's own NOTICE).
Input-method shell code here is original clean-room work;
no code was copied from OpenBangla (GPL-3.0) or Avro/riti
(MPL-2.0) — see `NOTICE`.
