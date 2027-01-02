# Arch package (maintainers + AUR)

`PKGBUILD` builds `okhor-app` from the tagged git source and
installs, mirroring the proven `.deb` layout:

| Path | Contents |
| --- | --- |
| `/usr/share/okhor/` | `libokhor.so`, `okhor_engine.py`, `okhor_ibus.py`, `okhor-ibus-engine`, `okhor.svg` |
| `/usr/share/ibus/component/okhor.xml` | IBus component (placeholders in `linux/okhor.xml` replaced with the installed paths) |
| `/usr/bin/okhor-gui` | Blood pkg/ui GUI app (headline) |
| `/usr/share/okhor/okhor-terminal-demo` | terminal demo (pkg/tui) |
| `/usr/share/applications/okhor-gui.desktop`, `/usr/share/icons/hicolor/scalable/apps/okhor-gui.svg` | GUI desktop entry + icon |
| `/usr/share/okhor/lib/libwgpu_native.so` | bundled wgpu runtime (only when present at build time) |
| `/usr/share/licenses/okhor-app/`, `/usr/share/doc/okhor-app/` | LICENSE, README |

Runtime deps: `ibus`, `python`, `python-gobject` (the `.deb`'s
`python3-gi` on Debian) plus the GUI's `vulkan-icd-loader`,
`wayland`, `libxcb`, `libxkbcommon`, `harfbuzz`, `fontconfig`,
`freetype2` (and a wgpu-native v29 runtime — system package
or the bundled copy). After installing, add **Okhor Bangla**
in the desktop's IBus settings (GNOME: Settings → Keyboard →
Input Sources → + → Bangla → Okhor Bangla).

## Build prerequisite: Blood 0.0.27

`build()` runs the Blood compiler, which is **not in the
official Arch repos**. Install it from the official release
archive (same source CI uses, checksum verified):

```sh
cd /tmp
curl -fLO https://github.com/anomalyco/blood/releases/download/v0.0.27/blood-0.0.27-linux-x86_64.tar.gz
curl -fLO https://github.com/anomalyco/blood/releases/download/v0.0.27/SHA256SUMS.txt
sha256sum -c SHA256SUMS.txt            # check the blood line
sudo install -d /opt/blood-0.0.27
sudo tar -xzf blood-0.0.27-linux-x86_64.tar.gz -C /opt/blood-0.0.27
export PATH=/opt/blood-0.0.27:$PATH   # blood binary + std-store live side by side
blood --version
```

Honest note: `blood pkg fetch` in `build()` downloads the
engine dependency (`blood-okhor`) at build time, like every
other Okhor build — `makepkg` here is not a fully offline
build. That is the current upstream reality, stated plainly
rather than hidden. Blood also shells out to `clang`/`lld`
(Clang 16+), which is why they are in `makedepends`.

## Build & install locally

```sh
cd packaging/arch
makepkg --printsrcinfo > .SRCINFO     # regenerate after editing PKGBUILD
makepkg -si                            # build + install (needs base-devel, git, blood)
# or build only, then: sudo pacman -U okhor-app-*.pkg.tar.zst
```

Verify the built package contents:

```sh
pacman -Qlp okhor-app-0.7.0-1-x86_64.pkg.tar.zst
```

## AUR submission

`PKGBUILD` + `.SRCINFO` in this directory are the AUR package
files. To publish: create https://aur.archlinux.org/okhor-app
(fork/push to `ssh://aur@aur.archlinux.org/okhor-app.git`) with
these two files; bump `pkgver`/`pkgrel` here on each release
and regenerate `.SRCINFO`. **Not yet submitted** — no AUR
account/SSH key is configured in CI; this is ready-to-submit,
not submitted. The release page also attaches the built
`.pkg.tar.zst` (`okhor-app-<ver>-1-x86_64.pkg.tar.zst`) for
direct `pacman -U` installs meanwhile.

## CI

`release.yml` job `arch` (and `ci.yml` job `arch`) build inside
an `archlinux:base` container on an Ubuntu runner (docker run;
a native `container:` job can't run `actions/checkout` there —
no git in the base image — and `makepkg` refuses to run as
root, so the build runs as a `builder` user with the workspace
mounted read/write only where needed):

* installs `base-devel git curl` + Blood 0.0.27 (above URL),
* checks `makepkg --printsrcinfo` matches the committed
  `.SRCINFO` (fails loudly on drift — regenerate it),
* release job: runs the committed `PKGBUILD` as-is against the
  `v<ver>` tag and attaches the `.pkg.tar.zst` to the release.
* ci job (no tag yet): builds the same `PKGBUILD` logic against
  a `git archive` tarball of the current checkout by patching
  only the `source=`/`sha256sums=` lines in a scratch copy —
  the committed `PKGBUILD` is never modified by CI.

Local syntax check anywhere: `bash -n packaging/arch/PKGBUILD`.
