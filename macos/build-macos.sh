#!/bin/sh
# Build the Okhor macOS input method bundle (Xcode-free, swiftc).
#
#   macos/build-macos.sh [path-to-libokhor.dylib]
#
# Default bridge path: bridge/libokhor.dylib (build it first:
#   blood build . --emit cdylib --target macos-arm64 -o bridge/libokhor.dylib
# on an Apple-silicon Mac, or macos-x64 on Intel). Output:
# build/OkhorInputMethod.app with the dylib in Contents/Frameworks.
# The bundle is ad-hoc signed when codesign is available.
set -eu
cd "$(dirname "$0")/.."
LIB="${1:-bridge/libokhor.dylib}"
APP="build/OkhorInputMethod.app"

if [ ! -f "$LIB" ]; then
    echo "error: $LIB not found" >&2
    echo "Build the bridge first, e.g.:" >&2
    echo "  blood build . --emit cdylib --target macos-arm64 -o bridge/libokhor.dylib" >&2
    exit 1
fi
command -v swiftc >/dev/null || { echo "error: swiftc required (Xcode CLT)" >&2; exit 1; }

rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Frameworks" "$APP/Contents/Resources"
cp macos/Info.plist "$APP/Contents/"
cp "$LIB" "$APP/Contents/Frameworks/libokhor.dylib"

swiftc -O -module-name OkhorInputMethod \
    -framework Cocoa -framework InputMethodKit \
    macos/Sources/main.swift macos/Sources/EngineBridge.swift \
    macos/Sources/OkhorInputController.swift macos/Sources/SettingsWindow.swift \
    -o "$APP/Contents/MacOS/OkhorInputMethod"

# Loader path so dyld finds libokhor.dylib in Contents/Frameworks.
if command -v install_name_tool >/dev/null; then
    install_name_tool -add_rpath @executable_path/../Frameworks \
        "$APP/Contents/MacOS/OkhorInputMethod" 2>/dev/null || true
fi
if command -v codesign >/dev/null; then
    codesign --force --deep -s - "$APP" 2>/dev/null || echo "note: ad-hoc codesign skipped/failed"
fi
echo "Built $APP"
echo "Install: macos/install-macos.sh"
