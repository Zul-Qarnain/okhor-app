#!/bin/sh
# Install Okhor as a system-wide IBus input method (per-user).
#
#   linux/install-linux.sh [--uninstall]
#
# Builds libokhor.so with Blood (or reuses bridge/libokhor.so),
# copies the engine + library to ~/.local/share/okhor/, writes
# the IBus component to ~/.local/share/ibus/component/, and
# restarts IBus if it is running. Afterwards add "Okhor Bangla"
# under Settings > Keyboard > Input Sources (GNOME) or your
# desktop's IBus settings, then switch to it like any IME.
set -eu
cd "$(dirname "$0")/.."
DEST="${XDG_DATA_HOME:-$HOME/.local/share}/okhor"
COMP_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/ibus/component"

if [ "${1:-}" = "--uninstall" ]; then
    rm -rf "$DEST" "$COMP_DIR/okhor.xml"
    ibus restart 2>/dev/null || true
    echo "Okhor IBus engine removed."
    exit 0
fi

if [ ! -f bridge/libokhor.so ]; then
    if command -v blood >/dev/null 2>&1; then
        echo "Building libokhor.so ..."
        blood pkg fetch >/dev/null
        blood build . --emit cdylib --emit-header bridge/okhor_abi.h \
            -o bridge/libokhor.so
    else
        echo "error: bridge/libokhor.so missing and no blood on PATH" >&2
        echo "Install Blood 0.0.27, or build libokhor.so first:" >&2
        echo "  blood build . --emit cdylib -o bridge/libokhor.so" >&2
        exit 1
    fi
fi

command -v python3 >/dev/null || { echo "error: python3 required" >&2; exit 1; }

mkdir -p "$DEST" "$COMP_DIR"
cp bridge/libokhor.so "$DEST/"
cp linux/okhor_engine.py linux/okhor_ibus.py linux/okhor.svg "$DEST/"
cp linux/okhor-ibus-engine "$DEST/"
chmod +x "$DEST/okhor-ibus-engine"

sed -e "s|@EXEC@|$DEST/okhor-ibus-engine|" \
    -e "s|@ICON@|$DEST/okhor.svg|" \
    linux/okhor.xml > "$COMP_DIR/okhor.xml"

if command -v ibus >/dev/null 2>&1; then
    ibus restart 2>/dev/null || true
    echo "IBus restarted."
else
    echo "note: ibus not found on PATH; install IBus for your desktop"
    echo "      (e.g. apt install ibus, then log in again)."
fi

echo ""
echo "Installed to $DEST"
echo "Now add the input method:"
echo "  GNOME : Settings > Keyboard > Input Sources > + > Bangla > Okhor Bangla"
echo "  other : your desktop's IBus/input-method settings, add 'okhor'"
echo "Type English (Avro Phonetic); Space commits + learns, 1-9 pick a"
echo "candidate, Backspace edits, Esc cancels. Switch layout from the"
echo "IBus panel's Okhor layout property."
