#!/bin/sh
# Register Okhor as a GNOME input source (idempotent) and verify
# that IBus sees the engine. Called by every Linux installer
# (tarball ./install.sh, linux/install-linux.sh, the AppImage's
# --install-ibus helper, and manually after a .deb/.pkg install
# via /usr/bin/okhor-register-ibus on Arch).
#
#   register-ibus.sh            add ('ibus','okhor') + restart + verify
#   register-ibus.sh --remove   remove the source again
#
# Never fatal on non-GNOME desktops: prints the manual steps.
set -u
ACTION="${1:-add}"
SCHEMA="org.gnome.desktop.input-sources"

_sources() {
    python3 - "$1" "$2" <<'PYEOF'
import ast, sys
action, cur = sys.argv[1], sys.argv[2].strip()
if cur.startswith("@as "):
    cur = cur[4:]
try:
    items = list(ast.literal_eval(cur)) if cur and cur != "[]" else []
except Exception:
    items = []
items = [tuple(x) for x in items]
entry = ("ibus", "okhor")
if action == "add":
    if entry not in items:
        items.append(entry)
else:
    items = [x for x in items if x != entry]
print("@as [" + ", ".join("(%r, %r)" % x for x in items) + "]")
PYEOF
}

if command -v gsettings >/dev/null 2>&1 && \
   gsettings list-schemas 2>/dev/null | grep -qx "$SCHEMA"; then
    if [ "$ACTION" = "--remove" ]; then
        NEW=$(_sources remove "$(gsettings get $SCHEMA sources)") || NEW=""
    else
        NEW=$(_sources add "$(gsettings get $SCHEMA sources)") || NEW=""
    fi
    if [ -n "$NEW" ]; then
        gsettings set $SCHEMA sources "$NEW" 2>/dev/null || \
            echo "note: could not update GNOME input sources; add Okhor Bangla in Settings > Keyboard > Input Sources"
        echo "GNOME input sources: $(gsettings get $SCHEMA sources 2>/dev/null)"
    fi
else
    echo "note: GNOME gsettings not found; add 'Okhor Bangla' (engine 'okhor')"
    echo "      in your desktop's IBus/input-method settings."
fi

if command -v ibus >/dev/null 2>&1; then
    ibus restart 2>/dev/null || ibus-daemon -drx 2>/dev/null || true
    sleep 1
    if ibus list-engine 2>/dev/null | grep -q "okhor"; then
        echo "IBus engine registered: $(ibus list-engine 2>/dev/null | grep -i okhor | head -1)"
    else
        echo "note: IBus does not list 'okhor' yet -- log out/in (or run: ibus restart),"
        echo "      then check 'ibus list-engine | grep -i okhor'."
    fi
fi
exit 0
