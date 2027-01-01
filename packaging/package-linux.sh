#!/bin/sh
# Build the Linux download artifacts from already-built inputs:
#   bridge/libokhor.so          (required)
#   okhor-app                   (optional terminal binary)
#   linux/{okhor_engine.py,okhor_ibus.py,okhor-ibus-engine,okhor.xml,okhor.svg}
#
#   packaging/package-linux.sh [v0.4.0] [outdir=dist]
#
# Outputs in <outdir>:
#   okhor-linux-x86_64-<tag>/...            staged tarball tree
#   okhor-linux-x86_64-<tag>.tar.gz         per-user install (./install.sh)
#   okhor-linux-x86_64_<ver>_amd64.deb      system-wide .deb
set -eu
cd "$(dirname "$0")/.."
TAG="${1:-v0.4.0}"
VER="${TAG#v}"
OUT="${2:-dist}"

[ -f bridge/libokhor.so ] || {
    echo "error: bridge/libokhor.so missing — build it first:" >&2
    echo "  blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so" >&2
    exit 1
}

NAME="okhor-linux-x86_64-$TAG"
STAGE="$OUT/$NAME"
rm -rf "$STAGE"
mkdir -p "$STAGE/engine"

cp bridge/libokhor.so "$STAGE/engine/"
cp linux/okhor_engine.py linux/okhor_ibus.py linux/okhor-ibus-engine \
   linux/okhor.xml linux/okhor.svg "$STAGE/engine/"
chmod +x "$STAGE/engine/okhor-ibus-engine"
cp packaging/linux/install.sh packaging/linux/uninstall.sh \
   packaging/linux/README.txt "$STAGE/"
chmod +x "$STAGE/install.sh" "$STAGE/uninstall.sh"
printf '%s\n' "$TAG" > "$STAGE/VERSION"
if [ -f okhor-app ]; then
    cp okhor-app "$STAGE/"
    chmod +x "$STAGE/okhor-app"
else
    echo "note: okhor-app terminal binary not built; tarball ships engine only" >&2
fi

mkdir -p "$OUT"
tar -czf "$OUT/$NAME.tar.gz" -C "$OUT" "$NAME"
echo "wrote $OUT/$NAME.tar.gz"
tar -tzf "$OUT/$NAME.tar.gz"

# ---- .deb (system-wide: /usr/share/okhor + IBus component) ----
DEBROOT="$OUT/.deb-root"
rm -rf "$DEBROOT"
mkdir -p "$DEBROOT/usr/share/okhor" \
         "$DEBROOT/usr/share/ibus/component" \
         "$DEBROOT/usr/share/doc/okhor-app" \
         "$DEBROOT/DEBIAN"
cp "$STAGE"/engine/libokhor.so \
   "$STAGE"/engine/okhor_engine.py \
   "$STAGE"/engine/okhor_ibus.py \
   "$STAGE"/engine/okhor-ibus-engine \
   "$STAGE"/engine/okhor.svg \
   "$DEBROOT/usr/share/okhor/"
[ -f "$STAGE/okhor-app" ] && cp "$STAGE/okhor-app" "$DEBROOT/usr/share/okhor/"
sed -e "s|@EXEC@|/usr/share/okhor/okhor-ibus-engine|" \
    -e "s|@ICON@|/usr/share/okhor/okhor.svg|" \
    linux/okhor.xml > "$DEBROOT/usr/share/ibus/component/okhor.xml"
cp packaging/linux/README.txt "$DEBROOT/usr/share/doc/okhor-app/README.txt"

cat > "$DEBROOT/DEBIAN/control" <<EOF
Package: okhor-app
Version: $VER
Section: utils
Priority: optional
Architecture: amd64
Maintainer: Mohammad Shihab Hossain <68942280+Zul-Qarnain@users.noreply.github.com>
Depends: ibus, python3, python3-gi
Homepage: https://github.com/Zul-Qarnain/okhor-app
Description: Okhor — Bangla keyboard (IBus input method)
 Type English (Avro Phonetic, Probhat, National, Munir Optima,
 Avro Easy, Bornona) and read live Bangla composition with
 ranked candidates in every app. After installing, add
 "Okhor Bangla" in your desktop's IBus input-method settings.
EOF

cat > "$DEBROOT/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = "configure" ] && command -v ibus >/dev/null 2>&1; then
    ibus restart 2>/dev/null || true
fi
exit 0
EOF
cat > "$DEBROOT/DEBIAN/postrm" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = "remove" ] || [ "$1" = "purge" ]; then
    if command -v ibus >/dev/null 2>&1; then
        ibus restart 2>/dev/null || true
    fi
fi
exit 0
EOF
chmod 0755 "$DEBROOT/DEBIAN/postinst" "$DEBROOT/DEBIAN/postrm"

DEB="$OUT/okhor-linux-x86_64_${VER}_amd64.deb"
dpkg-deb --build --root-owner-group "$DEBROOT" "$DEB"
echo "wrote $DEB"
dpkg-deb --contents "$DEB"
