# Packaging (maintainers)

How the downloadable release artifacts are assembled — the
same scripts run in `.github/workflows/release.yml` on a
`v*` tag and can be re-run locally for a dry build.

| Artifact | Built by | Contents |
| --- | --- | --- |
| `okhor-linux-x86_64-vX.Y.Z.tar.gz` | `packaging/package-linux.sh` | `engine/` (libokhor.so, okhor_engine.py, okhor_ibus.py, okhor-ibus-engine, okhor.xml, okhor.svg), `install.sh`/`uninstall.sh` (per-user, no build/network), `okhor-gui` Blood GUI binary (+ bundled `lib/libwgpu_native.so` when built), `okhor-terminal-demo`, README, VERSION |
| `okhor-linux-x86_64_X.Y.Z_amd64.deb` | `packaging/package-linux.sh` (dpkg-deb) | `/usr/share/okhor/*` + `/usr/share/ibus/component/okhor.xml` + maintainer scripts (IBus restart) |
| `okhor-app-X.Y.Z-1-x86_64.pkg.tar.zst` | `packaging/arch/PKGBUILD` via `makepkg` in an `archlinux:base` container (release.yml `arch` job) | `/usr/share/okhor/*` + `/usr/share/ibus/component/okhor.xml` + `/usr/bin/okhor-gui` + `/usr/share/okhor/okhor-terminal-demo`; AUR-ready files in `packaging/arch/` (see its README) |
| `Okhor-x86_64.AppImage` | `packaging/appimage/build-appimage.sh` (appimagetool) | Blood GUI app (+ terminal demo, bundled wgpu lib) + IBus engine files + `okhor-install-ibus` helper; an AppImage cannot register a system IME, so first run offers the per-user install to `~/.local/share/okhor` (see `packaging/appimage/README.md`) |
| `okhor-windows-x86_64-vX.Y.Z.zip` | `packaging/windows/package-windows.ps1` | okhor-tip.dll + okhor-bridge.dll + okhor-gui.exe (Blood GUI) + register/unregister-okhor.cmd + README |
| `okhor-macos-vX.Y.Z.zip` | `packaging/package-macos.sh` | OkhorInputMethod.app + okhor-gui (Blood GUI, when built) + install.sh/uninstall.sh + README |

Inputs must already be built in the repo root
(`bridge/libokhor.so|okhor-bridge.dll|libokhor.dylib`,
`okhor-gui` — `blood build okhorapp.gui.main -o okhor-gui`;
Linux GUI builds need wgpu-native v29 in `/usr/local`, see
`.github/workflows/ci.yml` — plus optional
`okhor-terminal-demo`, `build-win/Release/okhor-tip.dll`,
`build/OkhorInputMethod.app`) — release.yml builds them
first, then calls the packaging script, then attaches the
outputs (plus `SHA256SUMS.txt`) to the GitHub release.

Local dry-run (Linux):

```sh
blood pkg fetch
blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so
blood build okhorapp.gui.main -o okhor-gui
blood build okhorapp.main -o okhor-terminal-demo
sh packaging/package-linux.sh v0.7.0 dist
tar -tzf dist/okhor-linux-x86_64-v0.7.0.tar.gz
dpkg-deb --contents dist/okhor-linux-x86_64_0.7.0_amd64.deb
```

Arch + AppImage dry-runs (Linux):

```sh
# AppImage staging only (no appimagetool needed):
DRY_RUN=1 sh packaging/appimage/build-appimage.sh v0.7.0 dist
# Full AppImage (downloads appimagetool if absent):
sh packaging/appimage/build-appimage.sh v0.7.0 dist
./dist/Okhor-x86_64.AppImage --appimage-extract-and-run --version   # GUI --version exits before any window

# Arch: needs Blood 0.0.27 + clang/lld + base-devel (packaging/arch/README.md)
bash -n packaging/arch/PKGBUILD
cd packaging/arch && makepkg --printsrcinfo > .SRCINFO && makepkg
pacman -Qlp okhor-app-0.7.0-1-x86_64.pkg.tar.zst
```

Windows CMake note: `windows/CMakeLists.txt` defaults
`OKHOR_BRIDGE_DLL` to `../bridge/okhor-bridge.dll`. Do not
pass `-DOKHOR_BRIDGE_DLL=$PWD/bridge/okhor-bridge.dll` from
PowerShell — pwsh does not expand it the way bash does, and
CMake then treats the literal `$PWD/...` path (plus a stray
`.dll` argument) as the source file, failing the post-build
copy. Just omit the `-D` flag (CI does).
