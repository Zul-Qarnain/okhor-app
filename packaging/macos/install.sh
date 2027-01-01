#!/bin/sh
# Okhor installer for the macOS download zip.
# Copies OkhorInputMethod.app (sitting next to this script)
# to ~/Library/Input Methods and restarts the text-input UI.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
APP="$HERE/OkhorInputMethod.app"
DEST="$HOME/Library/Input Methods"

[ -d "$APP" ] || {
    echo "error: OkhorInputMethod.app not found next to this script" >&2
    echo "Keep this script and the .app together, inside the extracted zip." >&2
    exit 1
}
mkdir -p "$DEST"
rm -rf "$DEST/OkhorInputMethod.app"
cp -R "$APP" "$DEST/"
killall TextInputMenuAgent 2>/dev/null || true
echo "Installed to $DEST/OkhorInputMethod.app"
echo ""
echo "Next: add the keyboard:"
echo "  System Settings > Keyboard > Input Sources > + > Bangla > Okhor Bangla"
echo "If it does not appear, log out and back in, then look again."
