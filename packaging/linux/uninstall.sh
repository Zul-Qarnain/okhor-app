#!/bin/sh
# Remove the per-user Okhor IBus install (files copied by install.sh).
set -eu
DEST="${XDG_DATA_HOME:-$HOME/.local/share}/okhor"
COMP_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/ibus/component"
if [ -f "$DEST/register-ibus.sh" ]; then
    sh "$DEST/register-ibus.sh" --remove || true
fi
rm -rf "$DEST" "$COMP_DIR/okhor.xml"
rm -f "${XDG_DATA_HOME:-$HOME/.local/share}/applications/okhor-gui.desktop" \
      "${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/scalable/apps/okhor-gui.svg"
if command -v ibus >/dev/null 2>&1; then ibus restart 2>/dev/null || true; fi
echo "Okhor IBus engine removed from $DEST"
