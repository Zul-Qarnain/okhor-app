#!/bin/sh
# Build Okhor-x86_64.AppImage from already-built inputs:
#   bridge/libokhor.so   (required)
#   okhor-gui            (required Blood pkg/ui GUI binary)
#   okhor-terminal-demo  (optional pkg/tui demo binary)
#   libwgpu_native.so    (optional; bundled into usr/lib when
#                         found at ./, /usr/local/lib/, or
#                         ~/.local/wgpu-native/lib/)
#   linux/{okhor_engine.py,okhor_ibus.py,okhor-ibus-engine,okhor.xml,okhor.svg}
#
#   packaging/appimage/build-appimage.sh [v0.7.0] [outdir=dist] [--dry-run]
#   DRY_RUN=1 sh packaging/appimage/build-appimage.sh [tag] [outdir]
#
# AppDir contents:
#   AppRun                                  first-run IBus offer + GUI app
#   usr/bin/okhor-gui                       Blood pkg/ui GUI app
#   usr/bin/okhor-terminal-demo             terminal demo (optional)
#   usr/lib/libwgpu_native.so               wgpu runtime (when built)
#   usr/bin/okhor-install-ibus              per-user IBus install helper
#   usr/share/okhor/{libokhor.so,*.py,okhor-ibus-engine,okhor.xml,okhor.svg}
#   okhor.desktop, okhor.svg                AppImage integration
#   usr/share/doc/okhor/README.txt          honest AppImage README
#
# appimagetool resolution: $APPIMAGETOOL, else on PATH, else the
# official continuous release downloaded into <outdir>/.appimage/
# (run with --appimage-extract-and-run, so no FUSE needed in CI).
set -eu
cd "$(dirname "$0")/../.."
TAG="v0.7.0"
OUT="dist"
DRY_RUN="${DRY_RUN:-}"
for arg in "$@"; do
    case "$arg" in
        --dry-run) DRY_RUN=1 ;;
        v*) TAG="$arg" ;;
        *) OUT="$arg" ;;
    esac
done

[ -f bridge/libokhor.so ] || {
    echo "error: bridge/libokhor.so missing — build it first:" >&2
    echo "  blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so" >&2
    exit 1
}
[ -f okhor-gui ] || {
    echo "error: okhor-gui Blood GUI binary missing — build it first:" >&2
    echo "  blood build okhorapp.gui.main -o okhor-gui" >&2
    exit 1
}

APPDIR="$OUT/.appimage/Okhor.AppDir"
rm -rf "$OUT/.appimage"
mkdir -p "$APPDIR/usr/bin" \
         "$APPDIR/usr/share/okhor" \
         "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/scalable/apps" \
         "$APPDIR/usr/share/doc/okhor"

cp bridge/libokhor.so \
   linux/okhor_engine.py linux/okhor_ibus.py linux/okhor-ibus-engine \
   linux/okhor.xml linux/okhor.svg linux/register-ibus.sh \
   "$APPDIR/usr/share/okhor/"
chmod +x "$APPDIR/usr/share/okhor/okhor-ibus-engine"
cp okhor-gui "$APPDIR/usr/bin/okhor-gui"
chmod +x "$APPDIR/usr/bin/okhor-gui"
if [ -f okhor-terminal-demo ]; then
    cp okhor-terminal-demo "$APPDIR/usr/bin/okhor-terminal-demo"
    chmod +x "$APPDIR/usr/bin/okhor-terminal-demo"
fi
for lib in ./libwgpu_native.so /usr/local/lib/libwgpu_native.so \
           "$HOME/.local/wgpu-native/lib/libwgpu_native.so"; do
    if [ -f "$lib" ]; then
        mkdir -p "$APPDIR/usr/lib"
        cp "$lib" "$APPDIR/usr/lib/libwgpu_native.so"
        break
    fi
done
cp packaging/appimage/install-ibus.sh "$APPDIR/usr/bin/okhor-install-ibus"
chmod +x "$APPDIR/usr/bin/okhor-install-ibus"
cp packaging/appimage/okhor.desktop "$APPDIR/okhor.desktop"
cp packaging/appimage/okhor.desktop "$APPDIR/usr/share/applications/okhor.desktop"
cp linux/okhor.svg "$APPDIR/okhor.svg"
cp linux/okhor.svg "$APPDIR/usr/share/icons/hicolor/scalable/apps/okhor.svg"
ln -s okhor.svg "$APPDIR/.DirIcon"
printf '%s\n' "$TAG" > "$APPDIR/usr/share/doc/okhor/VERSION"
cp packaging/appimage/README-appimage.txt "$APPDIR/usr/share/doc/okhor/README.txt"

cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
# Okhor AppImage entry point.
#   (no args)        Blood GUI app; on first run (no per-user IBus
#                    component yet) offer the per-user install
#   --terminal       the pkg/tui terminal demo instead
#   --install-ibus / install-ibus   just do the per-user install
#   anything else    passed through to the GUI app
set -eu
HERE="${APPDIR:-}"
if [ -z "$HERE" ]; then
    HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
fi
export PATH="$HERE/usr/bin:$PATH"
# Bundled wgpu-native runtime (usr/lib) for the pkg/ui GUI.
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

case "${1:-}" in
    --install-ibus|install-ibus)
        shift
        exec okhor-install-ibus "$@"
        ;;
    --terminal)
        shift
        exec okhor-terminal-demo "$@"
        ;;
esac

COMP="${XDG_DATA_HOME:-$HOME/.local/share}/ibus/component/okhor.xml"
if [ ! -f "$COMP" ]; then
    echo "Okhor: the IBus keyboard engine is not installed for your user yet."
    echo "An AppImage cannot register a system keyboard by itself, so Okhor"
    echo "installs per-user to ~/.local/share/okhor (no sudo needed)."
    if [ -t 0 ]; then
        printf 'Install the Okhor IBus engine for your user now? [y/N] '
        read -r ans || ans=""
        case "$ans" in
            y|Y|yes|YES) okhor-install-ibus || true ;;
        esac
    else
        echo "Run './Okhor-x86_64.AppImage --install-ibus' in a terminal to install it."
    fi
    echo ""
fi

exec okhor-gui "$@"
EOF
chmod +x "$APPDIR/AppRun" "$APPDIR/usr/bin/okhor-install-ibus"

echo "staged $APPDIR:"
find "$APPDIR" | sort

if [ -n "$DRY_RUN" ]; then
    echo "dry-run: AppDir staged, appimagetool not invoked."
    exit 0
fi

# --- resolve appimagetool ---
TOOL=""
TOOL_FLAGS=""
if [ -n "${APPIMAGETOOL:-}" ]; then
    TOOL="$APPIMAGETOOL"
elif command -v appimagetool >/dev/null 2>&1; then
    TOOL=$(command -v appimagetool)
else
    TOOL="$OUT/.appimage/appimagetool-x86_64.AppImage"
    echo "appimagetool not found; downloading official continuous release..."
    curl -fSL --retry 3 -o "$TOOL" \
        "https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-x86_64.AppImage"
    chmod +x "$TOOL"
    TOOL_FLAGS="--appimage-extract-and-run"
fi

mkdir -p "$OUT"
ARCH=x86_64 "$TOOL" $TOOL_FLAGS "$APPDIR" "$OUT/Okhor-x86_64.AppImage"
chmod +x "$OUT/Okhor-x86_64.AppImage"
echo "wrote $OUT/Okhor-x86_64.AppImage"
ls -la "$OUT/Okhor-x86_64.AppImage"
