#!/bin/sh
# Package the Okhor GUI as an AppImage (best effort, honest).
#
#   packaging/linux/package-appimage.sh [outdir=dist]
#
# Inputs (already built): ./okhor-gui (Blood pkg/ui), bridge/libokhor.so.
# A finished, portable .AppImage needs two extra tools that
# are not in a bare CI image:
#   * linuxdeploy — copies the binary's shared libs (incl.
#     libwgpu_native.so when present) into the AppDir, or
#   * appimagetool — extracts the AppDir into one file.
# If they are present this script produces
# dist/Okhor-x86_64.AppImage. Otherwise it still builds a
# complete dist/Okhor.AppDir tree (usr/bin/okhor-gui,
# usr/lib/libokhor.so, desktop file, icon, AppRun) and tells
# you exactly which tool to run to finish the job. The
# tarball/.deb remain the primary Linux artifacts; the
# AppImage is a convenience for non-dpkg/Arch systems — on
# Arch, prefer the PKGBUILD next to this script.
set -eu
cd "$(dirname "$0")/../.."
OUT="${1:-dist}"
GUI_BIN="./okhor-gui"
[ -f "$GUI_BIN" ] || { echo "error: $GUI_BIN missing — build it first (blood build okhorapp.gui.main -o okhor-gui)" >&2; exit 1; }
[ -f bridge/libokhor.so ] || { echo "error: bridge/libokhor.so missing" >&2; exit 1; }

APP="Okhor"
APPDIR="$OUT/$APP.AppDir"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib" \
         "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/scalable/apps"
cp "$GUI_BIN" "$APPDIR/usr/bin/okhor-gui"
cp bridge/libokhor.so "$APPDIR/usr/lib/"
cp gui/okhor-gui.desktop "$APPDIR/usr/share/applications/"
cp gui/okhor-gui.svg "$APPDIR/usr/share/icons/hicolor/scalable/apps/"
cp gui/okhor-gui.svg "$APPDIR/okhor-gui.svg"
cp gui/okhor-gui.desktop "$APPDIR/okhor-gui.desktop"
sed -i 's|^Exec=okhor-gui|Exec=okhor-gui|' "$APPDIR/usr/share/applications/okhor-gui.desktop"
cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
HERE=$(dirname "$(readlink -f "$0")")
export OKHOR_BRIDGE="$HERE/usr/lib/libokhor.so"
exec "$HERE/usr/bin/okhor-gui" "$@"
EOF
chmod +x "$APPDIR/AppRun" "$APPDIR/usr/bin/okhor-gui"
echo "AppDir ready: $APPDIR"

if command -v linuxdeploy >/dev/null 2>&1; then
    linuxdeploy --appdir "$APPDIR" -e "$APPDIR/usr/bin/okhor-gui" \
        -d "$APPDIR/okhor-gui.desktop" -i "$APPDIR/okhor-gui.svg" \
        --create-appimage 2>/dev/null || \
        linuxdeploy --appdir "$APPDIR" -e "$APPDIR/usr/bin/okhor-gui" \
        -d "$APPDIR/okhor-gui.desktop" -i "$APPDIR/okhor-gui.svg"
    echo "linuxdeploy ran; look for Okhor-*.AppImage in $OUT or the repo root."
elif command -v appimagetool >/dev/null 2>&1; then
    (cd "$OUT" && appimagetool "$APP.AppDir" "Okhor-x86_64.AppImage")
    echo "wrote $OUT/Okhor-x86_64.AppImage (note: shared libs not bundled without linuxdeploy)"
else
    echo "note: neither linuxdeploy nor appimagetool found — Okhor.AppDir is run-ready"
    echo "      as-is ($APPDIR/AppRun), but a single-file .AppImage needs one of them:"
    echo "      https://github.com/linuxdeploy/linuxdeploy/releases"
    echo "      https://github.com/AppImage/appimagetool/releases"
fi
