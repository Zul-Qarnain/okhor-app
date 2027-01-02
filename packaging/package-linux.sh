#!/bin/sh
# Build the Linux download artifacts from already-built inputs:
#   bridge/libokhor.so          (required)
#   okhor-gui                   (Blood pkg/ui GUI binary; required
#                                by release CI — the headline app)
#   okhor-terminal-demo         (optional pkg/tui demo binary)
#   libwgpu_native.so           (optional; bundled next to the GUI
#                                when found at ./libwgpu_native.so,
#                                /usr/local/lib/, or
#                                ~/.local/wgpu-native/lib/)
#   linux/{okhor_engine.py,okhor_ibus.py,okhor-ibus-engine,okhor.xml,okhor.svg}
#
#   packaging/package-linux.sh [v0.7.0] [outdir=dist]
#
# Outputs in <outdir>:
#   okhor-linux-x86_64-<tag>/...            staged tarball tree
#   okhor-linux-x86_64-<tag>.tar.gz         per-user install (./install.sh)
#   okhor-linux-x86_64_<ver>_amd64.deb      system-wide .deb
set -eu
cd "$(dirname "$0")/.."
TAG="${1:-v0.7.0}"
VER="${TAG#v}"
OUT="${2:-dist}"

[ -f bridge/libokhor.so ] || {
    echo "error: bridge/libokhor.so missing — build it first:" >&2
    echo "  blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so" >&2
    exit 1
}

NAME="okhor-linux-x86_64-$TAG"
STAGE="$OUT/$NAME"
rm -rf "$STAGE"
mkdir -p "$STAGE/engine"

cp bridge/libokhor.so "$STAGE/engine/"
cp linux/okhor_engine.py linux/okhor_ibus.py linux/okhor-ibus-engine \
   linux/okhor.xml linux/okhor.svg linux/register-ibus.sh "$STAGE/engine/"
chmod +x "$STAGE/engine/okhor-ibus-engine"
cp packaging/linux/install.sh packaging/linux/uninstall.sh \
   packaging/linux/README.txt "$STAGE/"
chmod +x "$STAGE/install.sh" "$STAGE/uninstall.sh"
printf '%s\n' "$TAG" > "$STAGE/VERSION"
if [ -f okhor-terminal-demo ]; then
    cp okhor-terminal-demo "$STAGE/"
    chmod +x "$STAGE/okhor-terminal-demo"
else
    echo "note: okhor-terminal-demo not built; tarball ships without the terminal demo" >&2
fi
# Secondary Blood pkg/ui settings window (v0.7.0: the IBus
# system keyboard is the headline product; no Qt anywhere).
if [ -f ./okhor-gui ]; then
    cp ./okhor-gui "$STAGE/okhor-gui"
    chmod +x "$STAGE/okhor-gui"
    cp gui/okhor-gui.desktop gui/okhor-gui.svg "$STAGE/"
    # Bundle the wgpu-native v29 runtime next to the binary so
    # the GUI runs on machines without a system install; point
    # the binary at it with patchelf when available (the ui
    # link also records /usr/local/lib as a fallback rpath).
    for lib in ./libwgpu_native.so /usr/local/lib/libwgpu_native.so \
               "$HOME/.local/wgpu-native/lib/libwgpu_native.so"; do
        if [ -f "$lib" ]; then
            mkdir -p "$STAGE/lib"
            cp "$lib" "$STAGE/lib/libwgpu_native.so"
            if command -v patchelf >/dev/null 2>&1; then
                patchelf --set-rpath '$ORIGIN/lib:/usr/local/lib' "$STAGE/okhor-gui" || true
            fi
            break
        fi
    done
else
    echo "note: okhor-gui (Blood GUI) not built; tarball ships engine only — headless build still works without wgpu; build: blood build okhorapp.gui.main -o okhor-gui" >&2
fi

mkdir -p "$OUT"
tar -czf "$OUT/$NAME.tar.gz" -C "$OUT" "$NAME"
echo "wrote $OUT/$NAME.tar.gz"
tar -tzf "$OUT/$NAME.tar.gz"

# ---- .deb (system-wide: /usr/share/okhor + IBus component) ----
DEBROOT="$OUT/.deb-root"
rm -rf "$DEBROOT"
mkdir -p "$DEBROOT/usr/share/okhor" \
         "$DEBROOT/usr/share/ibus/component" \
         "$DEBROOT/usr/share/applications" \
         "$DEBROOT/usr/share/icons/hicolor/scalable/apps" \
         "$DEBROOT/usr/bin" \
         "$DEBROOT/usr/share/doc/okhor-app" \
         "$DEBROOT/DEBIAN"
cp "$STAGE"/engine/libokhor.so \
   "$STAGE"/engine/okhor_engine.py \
   "$STAGE"/engine/okhor_ibus.py \
   "$STAGE"/engine/okhor-ibus-engine \
   "$STAGE"/engine/okhor.svg \
   "$STAGE"/engine/register-ibus.sh \
   "$DEBROOT/usr/share/okhor/"
[ -f "$STAGE/okhor-terminal-demo" ] && cp "$STAGE/okhor-terminal-demo" "$DEBROOT/usr/share/okhor/"
if [ -f "$STAGE/okhor-gui" ]; then
    cp "$STAGE/okhor-gui" "$DEBROOT/usr/share/okhor/"
    chmod +x "$DEBROOT/usr/share/okhor/okhor-gui"
    cp "$STAGE/okhor-gui" "$DEBROOT/usr/bin/okhor-gui"
    chmod +x "$DEBROOT/usr/bin/okhor-gui"
    # Bundled wgpu-native runtime (see tarball staging above).
    if [ -f "$STAGE/lib/libwgpu_native.so" ]; then
        mkdir -p "$DEBROOT/usr/share/okhor/lib"
        cp "$STAGE/lib/libwgpu_native.so" "$DEBROOT/usr/share/okhor/lib/"
        if command -v patchelf >/dev/null 2>&1; then
            patchelf --set-rpath '$ORIGIN/../share/okhor/lib:/usr/local/lib' \
                "$DEBROOT/usr/bin/okhor-gui" || true
            patchelf --set-rpath '$ORIGIN/lib:/usr/local/lib' \
                "$DEBROOT/usr/share/okhor/okhor-gui" || true
        fi
    fi
    cp "$STAGE/okhor-gui.desktop" "$DEBROOT/usr/share/applications/"
    cp "$STAGE/okhor-gui.svg" "$DEBROOT/usr/share/icons/hicolor/scalable/apps/"
fi
sed -e "s|@EXEC@|/usr/share/okhor/okhor-ibus-engine|" \
    -e "s|@ICON@|/usr/share/okhor/okhor.svg|" \
    linux/okhor.xml > "$DEBROOT/usr/share/ibus/component/okhor.xml"
cp packaging/linux/README.txt "$DEBROOT/usr/share/doc/okhor-app/README.txt"

cat > "$DEBROOT/DEBIAN/control" <<EOF
Package: okhor-app
Version: $VER
Section: utils
Priority: optional
Architecture: amd64
Maintainer: Mohammad Shihab Hossain <68942280+Zul-Qarnain@users.noreply.github.com>
Depends: ibus, python3, python3-gi, libvulkan1, libwayland-client0, libxcb1, libxkbcommon0, libharfbuzz0b, libfontconfig1, libfreetype6
Homepage: https://github.com/Zul-Qarnain/okhor-app
Description: Okhor — Bangla keyboard (IBus input method)
 Type English (Avro Phonetic, Probhat, National, Munir Optima,
 Avro Easy, Bornona) and read live Bangla composition with
 ranked candidates in every app. After installing, add
 "Okhor Bangla" in your desktop's IBus input-method settings.
EOF

cat > "$DEBROOT/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = "configure" ] && command -v ibus >/dev/null 2>&1; then
    ibus restart 2>/dev/null || true
fi
# Per-user GNOME registration cannot run as root here; the
# installing user runs the same one-command helper the
# tarball installer runs:
#   sh /usr/share/okhor/register-ibus.sh
# (adds ('ibus','okhor') to input sources, verifies the
# engine lists -- the top-bar অ icon when Okhor is active).
exit 0
EOF
cat > "$DEBROOT/DEBIAN/postrm" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = "remove" ] || [ "$1" = "purge" ]; then
    if command -v ibus >/dev/null 2>&1; then
        ibus restart 2>/dev/null || true
    fi
fi
exit 0
EOF
chmod 0755 "$DEBROOT/DEBIAN/postinst" "$DEBROOT/DEBIAN/postrm"

DEB="$OUT/okhor-linux-x86_64_${VER}_amd64.deb"
dpkg-deb --build --root-owner-group "$DEBROOT" "$DEB"
echo "wrote $DEB"
dpkg-deb --contents "$DEB"
