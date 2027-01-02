#!/bin/sh
# Okhor installer for the Linux download tarball.
# No building, no network: copies the bundled engine + IBus
# component into your home directory and restarts IBus.
#
#   ./install.sh              install for the current user
#   ./uninstall.sh            remove it again
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DEST="${XDG_DATA_HOME:-$HOME/.local/share}/okhor"
COMP_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/ibus/component"

command -v python3 >/dev/null 2>&1 || {
    echo "error: python3 is required but was not found on PATH" >&2
    echo "Install it first, e.g.: sudo apt install python3" >&2
    exit 1
}
[ -f "$HERE/engine/libokhor.so" ] || {
    echo "error: engine/libokhor.so missing — did you extract the whole tarball?" >&2
    exit 1
}

mkdir -p "$DEST" "$COMP_DIR"
cp "$HERE"/engine/libokhor.so \
   "$HERE"/engine/okhor_engine.py \
   "$HERE"/engine/okhor_ibus.py \
   "$HERE"/engine/okhor-ibus-engine \
   "$HERE"/engine/okhor.svg \
   "$DEST/"
chmod +x "$DEST/okhor-ibus-engine"

# GUI app (headline, Blood pkg/ui): window + desktop entry.
APPS_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ICON_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/scalable/apps"
if [ -f "$HERE/okhor-gui" ]; then
    cp "$HERE/okhor-gui" "$DEST/"
    chmod +x "$DEST/okhor-gui"
    # Bundled wgpu-native v29 runtime: install beside the gui
    # binary and (when patchelf is available) point the binary
    # at it via $ORIGIN/lib; the binary also falls back to a
    # system libwgpu_native.so through /usr/local/lib.
    if [ -f "$HERE/lib/libwgpu_native.so" ]; then
        mkdir -p "$DEST/lib"
        cp "$HERE/lib/libwgpu_native.so" "$DEST/lib/"
        if command -v patchelf >/dev/null 2>&1; then
            patchelf --set-rpath '$ORIGIN/lib:/usr/local/lib' "$DEST/okhor-gui" 2>/dev/null || true
        else
            echo "note: patchelf not found; if the GUI fails to start, install wgpu-native v29 or run with LD_LIBRARY_PATH=$DEST/lib"
        fi
    fi
    mkdir -p "$APPS_DIR" "$ICON_DIR"
    cp "$HERE/okhor-gui.svg" "$ICON_DIR/okhor-gui.svg"
    sed -e "s|^Exec=okhor-gui|Exec=$DEST/okhor-gui|" \
        -e "s|^Icon=okhor-gui|Icon=$ICON_DIR/okhor-gui.svg|" \
        "$HERE/okhor-gui.desktop" > "$APPS_DIR/okhor-gui.desktop"
    echo "GUI app installed ('Okhor Bangla Keyboard' in your app list)."
else
    echo "note: bundled okhor-gui not found; skipping the GUI app (IBus engine only)."
fi

sed -e "s|@EXEC@|$DEST/okhor-ibus-engine|" \
    -e "s|@ICON@|$DEST/okhor.svg|" \
    "$HERE/engine/okhor.xml" > "$COMP_DIR/okhor.xml"

if command -v ibus >/dev/null 2>&1; then
    ibus restart 2>/dev/null || true
    echo "IBus restarted."
else
    echo "note: 'ibus' was not found on PATH."
    echo "      Install IBus for your desktop (e.g. sudo apt install ibus),"
    echo "      log out and back in, then add Okhor Bangla as an input source."
fi

echo ""
echo "Okhor installed to $DEST"
echo ""
echo "Next: add the keyboard:"
echo "  GNOME : Settings > Keyboard > Input Sources > + > Bangla > Okhor Bangla"
echo "  KDE   : System Settings > Input Devices > Keyboard > Configure Input"
echo "          Methods (IBus) > add 'Okhor Bangla'"
echo "  other : your desktop's IBus settings, engine 'okhor'"
echo ""
echo "Type English (Avro Phonetic) and read Bangla. Keys:"
echo "  Space / Enter  commit + learn the top candidate"
echo "  1-9            pick a candidate while composing"
echo "  Backspace      edit,  Esc cancel"
echo "  layout         switch from the IBus panel's Okhor property"
echo ""
echo "GUI app: launch 'Okhor Bangla Keyboard' (typing test + settings window)."
echo "A terminal demo may also be bundled: ./okhor-terminal-demo (demo only; no tray/top-bar — pkg/ui has no tray API yet)."
