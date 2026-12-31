#!/bin/sh
# Install the Okhor input method bundle for the current user.
# Copies build/OkhorInputMethod.app to ~/Library/Input Methods,
# then restarts the text-input UI agents. Afterwards add
# "Okhor Bangla" in System Settings > Keyboard > Input Sources.
set -eu
cd "$(dirname "$0")/.."
APP="build/OkhorInputMethod.app"
DEST="$HOME/Library/Input Methods"
if [ ! -d "$APP" ]; then
    echo "error: $APP missing; run macos/build-macos.sh first" >&2
    exit 1
fi
mkdir -p "$DEST"
rm -rf "$DEST/OkhorInputMethod.app"
cp -R "$APP" "$DEST/"
killall TextInputMenuAgent 2>/dev/null || true
echo "Installed to $DEST/OkhorInputMethod.app"
echo "Add it in System Settings > Keyboard > Input Sources (+ > Bangla > Okhor)."
echo "If it does not appear, log out and back in."
