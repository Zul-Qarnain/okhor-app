#!/bin/sh
# Remove OkhorInputMethod.app from ~/Library/Input Methods.
set -eu
DEST="$HOME/Library/Input Methods/OkhorInputMethod.app"
rm -rf "$DEST"
killall TextInputMenuAgent 2>/dev/null || true
echo "Removed $DEST"
echo "Also remove 'Okhor Bangla' from System Settings > Keyboard > Input Sources if listed."
