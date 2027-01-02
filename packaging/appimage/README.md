# AppImage (maintainers)

`build-appimage.sh` packs the already-built inputs
(`bridge/libokhor.so`, `okhor-gui` Blood GUI binary, optional
`okhor-terminal-demo` — same inputs as
`packaging/package-linux.sh`) into
`Okhor-x86_64.AppImage`:

| AppDir path | Contents |
| --- | --- |
| `AppRun` | entry: `--install-ibus` / `--terminal` pass-through, first-run offer, then the GUI app |
| `usr/bin/okhor-gui` | Blood pkg/ui GUI app |
| `usr/bin/okhor-terminal-demo` | terminal demo (optional) |
| `usr/lib/libwgpu_native.so` | bundled wgpu runtime (when built; AppRun puts `usr/lib` on `LD_LIBRARY_PATH`) |
| `usr/bin/okhor-install-ibus` | per-user IBus install helper (`install-ibus.sh`) |
| `usr/share/okhor/*` | `libokhor.so`, `okhor_engine.py`, `okhor_ibus.py`, `okhor-ibus-engine`, `okhor.xml` (template), `okhor.svg` |
| `okhor.desktop`, `okhor.svg`, `.DirIcon` | AppImage desktop integration |
| `usr/share/doc/okhor/README.txt` | `README-appimage.txt` (shipped inside the image) |

## The honest IBus limitation

An AppImage **cannot register a system keyboard**: it runs
from its own read-only mount and typically without privileges,
while IBus only loads components from
`/usr/share/ibus/component/` or `~/.local/share/ibus/component/`.
So the AppImage does the per-user install instead:

* `AppRun` checks for `~/.local/share/ibus/component/okhor.xml`;
  missing + interactive terminal → asks `[y/N]` and runs the
  helper on yes. Non-interactive → prints the one-liner.
* `./Okhor-x86_64.AppImage --install-ibus` runs the helper
  directly: copies the engine to `~/.local/share/okhor/`,
  templates the component into the per-user component dir,
  restarts IBus. No sudo, no network, no building.
* IBus + python3-gi must already exist on the host (the
  AppImage deliberately does not bundle IBus/python — they are
  desktop-session services, not app libraries).

The `README-appimage.txt` inside the image says all of this to
end users, including pointing system-wide-preferring users to
the Arch package / .deb.

## Build

```sh
blood pkg fetch
blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so
blood build okhorapp.main -o okhor-app
DRY_RUN=1 sh packaging/appimage/build-appimage.sh v0.7.0 dist   # stage + list only
sh packaging/appimage/build-appimage.sh v0.7.0 dist             # full build
```

`appimagetool` resolution: `$APPIMAGETOOL` env, else `PATH`,
else the official `continuous` AppImageKit release is
downloaded to `dist/.appimage/` and run with
`--appimage-extract-and-run` (no FUSE needed — CI runners and
containers usually lack FUSE). Output: `dist/Okhor-x86_64.AppImage`
(name kept unversioned/stable like the download page expects).

Smoke test a built image:

```sh
./dist/Okhor-x86_64.AppImage --help        # terminal app flags, no UI
./dist/Okhor-x86_64.AppImage --install-ibus  # per-user install into a throwaway HOME
HOME=$(mktemp -d) ./dist/Okhor-x86_64.AppImage --install-ibus
```

## CI

`release.yml` job `appimage` builds on `ubuntu-latest` with
`acifani/setup-blood` (same as the `linux` job), runs
`build-appimage.sh`, and the release job attaches
`Okhor-x86_64.AppImage` + adds it to `SHA256SUMS.txt`.
`ci.yml` job `appimage` does the same build on every push
(artifact only, nothing attached).
