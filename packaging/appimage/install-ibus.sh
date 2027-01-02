#!/bin/sh
# Okhor: per-user IBus install helper (shipped inside the AppImage
# as usr/bin/okhor-install-ibus; also usable from any prefix with
# a share/okhor layout, e.g. /usr).
#
# An AppImage cannot register a system input method by itself:
# IBus only loads components from system dirs or the per-user
# ~/.local/share/ibus/component/. This helper copies the bundled
# engine next to ~/.local/share/okhor/, writes the component
# there, and restarts IBus. No sudo, no network.
#
#   okhor-install-ibus          install for the current user
#   (from the AppImage:)  ./Okhor-x86_64.AppImage --install-ibus
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ENGINE="$HERE/../share/okhor"
DEST="${XDG_DATA_HOME:-$HOME/.local/share}/okhor"
COMP_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/ibus/component"

[ -f "$ENGINE/libokhor.so" ] || {
    echo "error: engine files not found at $ENGINE" >&2
    echo "Run this from the Okhor AppImage (./Okhor-x86_64.AppImage --install-ibus)" >&2
    echo "or from an installed /usr prefix layout (share/okhor next to bin/)." >&2
    exit 1
}
for f in okhor_engine.py okhor_ibus.py okhor-ibus-engine okhor.svg okhor.xml register-ibus.sh; do
    [ -f "$ENGINE/$f" ] || { echo "error: $ENGINE/$f missing" >&2; exit 1; }
done
command -v python3 >/dev/null 2>&1 || {
    echo "error: python3 is required (Arch: sudo pacman -S python)" >&2
    exit 1
}

mkdir -p "$DEST" "$COMP_DIR"
cp "$ENGINE/libokhor.so" "$ENGINE/okhor_engine.py" "$ENGINE/okhor_ibus.py" \
   "$ENGINE/okhor-ibus-engine" "$ENGINE/okhor.svg" "$ENGINE/okhor.xml" \
   "$ENGINE/register-ibus.sh" "$DEST/"
chmod +x "$DEST/okhor-ibus-engine"

sed -e "s|@EXEC@|$DEST/okhor-ibus-engine|" \
    -e "s|@ICON@|$DEST/okhor.svg|" \
    "$ENGINE/okhor.xml" > "$COMP_DIR/okhor.xml"

if command -v ibus >/dev/null 2>&1; then
    ibus restart 2>/dev/null || true
    echo "IBus restarted."
else
    echo "note: 'ibus' was not found on PATH."
    echo "      Install IBus for your desktop (e.g. sudo pacman -S ibus), log in again,"
    echo "      then add Okhor Bangla as an input source."
fi
# Add ('ibus','okhor') to GNOME input sources + verify listing.
sh "$DEST/register-ibus.sh" || true

echo ""
echo "Okhor IBus engine installed for this user:"
echo "  $DEST"
echo "  $COMP_DIR/okhor.xml"
echo ""
echo "Okhor was added to GNOME input sources when gsettings is"
echo "available (top bar shows অ while active; Super+Space switches)."
echo "Otherwise add the keyboard manually:"
echo "  GNOME : Settings > Keyboard > Input Sources > + > Bangla > Okhor Bangla"
echo "  KDE   : System Settings > Input Devices > Keyboard > Configure Input"
echo "          Methods (IBus) > add 'Okhor Bangla'"
echo "  other : your desktop's IBus settings, engine 'okhor'"
echo ""
echo "Uninstall: rm -rf \"$DEST\" \"$COMP_DIR/okhor.xml\" && ibus restart"
