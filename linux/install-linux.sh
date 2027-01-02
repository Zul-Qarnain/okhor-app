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
    if [ -f "$DEST/register-ibus.sh" ]; then
        sh "$DEST/register-ibus.sh" --remove || true
    fi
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
cp linux/okhor_engine.py linux/okhor_ibus.py linux/okhor.svg \
   linux/register-ibus.sh "$DEST/"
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
    echo "      (e.g. sudo apt install ibus python3-gi, then log in again)."
fi
# Adds ('ibus','okhor') to GNOME input sources, restarts IBus
# and verifies `ibus list-engine` shows okhor (top-bar অ icon
# appears in GNOME once Okhor is the active input source).
sh "$DEST/register-ibus.sh" || true

echo ""
echo "Installed to $DEST"
echo "The installer added Okhor to GNOME input sources when gsettings"
echo "is available. If not, add it manually:"
echo "  GNOME : Settings > Keyboard > Input Sources > + > Bangla > Okhor Bangla"
echo "  other : your desktop's IBus/input-method settings, add 'okhor'"
echo "Switch with Super+Space (GNOME default); the top bar shows অ"
echo "while Okhor is active. Type English (Avro Phonetic); Space"
echo "commits the selected candidate + learns (and passes through),"
echo "Arrows/Tab move the selection, 1-9 pick a candidate,"
echo "Backspace edits, Esc cancels. Switch layout from the IBus"
echo "panel's Okhor layout property. The Blood pkg/ui window"
echo "('Okhor Bangla Keyboard') is a secondary settings/typing-test"
echo "window only -- the system keyboard is this IBus engine."
