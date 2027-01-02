#!/bin/sh
# Build the macOS download zip from the built bundle:
#   build/OkhorInputMethod.app   (macos/build-macos.sh output)
#   okhor-gui                      (optional Blood pkg/ui GUI binary;
#                                   `blood build okhorapp.gui.main`)
#
#   packaging/package-macos.sh [v0.7.0] [outdir=dist]
#
# Output: <outdir>/okhor-macos-<tag>.zip containing
# OkhorInputMethod.app + okhor-gui (when built) +
# install.sh/uninstall.sh + README.txt.
set -eu
cd "$(dirname "$0")/.."
TAG="${1:-v0.7.0}"
OUT="${2:-dist}"
APP="build/OkhorInputMethod.app"

[ -d "$APP" ] || {
    echo "error: $APP missing — build it first: macos/build-macos.sh bridge/libokhor.dylib" >&2
    exit 1
}

NAME="okhor-macos-$TAG"
STAGE="$OUT/$NAME"
rm -rf "$STAGE"
mkdir -p "$STAGE"
cp -R "$APP" "$STAGE/OkhorInputMethod.app"
# Blood pkg/ui GUI (Metal; no wgpu needed on macOS). The old
# Swift menu-bar extra is gone in v0.6.0 — pkg/ui has no
# status-item API, so the GUI is a regular window binary.
if [ -f okhor-gui ]; then
    cp okhor-gui "$STAGE/okhor-gui"
    chmod +x "$STAGE/okhor-gui"
else
    echo "note: okhor-gui (Blood GUI) not built; zip ships the input method only" >&2
fi
cp packaging/macos/install.sh packaging/macos/uninstall.sh \
   packaging/macos/README.txt "$STAGE/"
printf '%s\n' "$TAG" > "$STAGE/VERSION"

ZIP="$OUT/$NAME.zip"
rm -f "$ZIP"
if command -v zip >/dev/null 2>&1; then
    (cd "$OUT" && zip -r -y "$NAME.zip" "$NAME" >/dev/null)
elif command -v ditto >/dev/null 2>&1; then
    ditto -c -k --sequesterRsrc --keepParent "$STAGE" "$ZIP"
else
    python3 - "$STAGE" "$ZIP" <<'PY'
import sys, zipfile, os
stage, zpath = sys.argv[1], sys.argv[2]
root = os.path.dirname(stage)
with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
    for dirpath, dirnames, filenames in os.walk(stage):
        for f in filenames:
            full = os.path.join(dirpath, f)
            z.write(full, os.path.relpath(full, root))
PY
fi
echo "wrote $ZIP"
python3 -c "import zipfile,sys; print('\n'.join(zipfile.ZipFile(sys.argv[1]).namelist()))" "$ZIP" 2>/dev/null || unzip -l "$ZIP"
