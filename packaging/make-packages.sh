#!/usr/bin/env bash
# Builds the release files of mbprint from a configured and built CMake tree.
#
# Usage: packaging/make-packages.sh BUILD_DIR OUT_DIR
#
# Creates in OUT_DIR:
#   mbprint_VERSION_ARCH.deb              Debian / Ubuntu package (dependencies from dpkg-shlibdeps)
#   mbprint-VERSION-linux-MACHINE.tar.gz  binary, man page, README and LICENSE
#   SHA256SUMS
# Needs dpkg-deb and dpkg-shlibdeps (package dpkg-dev).
set -euo pipefail

BUILD=$(cd "$1" && pwd)
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
SRC=$(cd "$(dirname "$0")/.." && pwd)

VERSION=$(sed -n 's/^project(mbprint VERSION \([0-9][0-9.]*\).*/\1/p' "$SRC/CMakeLists.txt")
[ -n "$VERSION" ] || { echo "cannot read the version from CMakeLists.txt" >&2; exit 1; }
ARCH=$(dpkg --print-architecture)
MACHINE=$(uname -m)

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

# Install into a staging tree with the /usr layout of the package
DESTDIR="$WORK/stage" cmake --install "$BUILD" --prefix /usr > /dev/null
BIN="$WORK/stage/usr/bin/mbprint"
[ -x "$BIN" ] || { echo "mbprint not installed from $BUILD" >&2; exit 1; }

# ---- .deb (built in debian/mbprint, where dpkg-shlibdeps expects it)
DEB="$WORK/shlibs/debian/mbprint"
mkdir -p "$(dirname "$DEB")"
cp -a "$WORK/stage" "$DEB"
gzip -9n "$DEB/usr/share/man/man1/mbprint.1"
find "$DEB" -type d -exec chmod 755 {} +
find "$DEB/usr/share" -type f -exec chmod 644 {} +
chmod 755 "$DEB/usr/bin/mbprint"
mkdir -p "$DEB/DEBIAN"   # marks the package root for dpkg-shlibdeps

printf 'Source: mbprint\n\nPackage: mbprint\nArchitecture: %s\n' "$ARCH" > "$WORK/shlibs/debian/control"
DEPENDS=$(cd "$WORK/shlibs" && dpkg-shlibdeps -O debian/mbprint/usr/bin/mbprint | sed -n 's/^shlibs:Depends=//p')
[ -n "$DEPENDS" ] || { echo "dpkg-shlibdeps found no dependencies" >&2; exit 1; }

cat > "$DEB/DEBIAN/control" <<EOF
Package: mbprint
Version: $VERSION
Architecture: $ARCH
Maintainer: mbprint project <https://github.com/tdolata/mbprint>
Installed-Size: $(du -sk "$DEB/usr" | cut -f1)
Depends: $DEPENDS
Section: utils
Priority: optional
Homepage: https://github.com/tdolata/mbprint
Description: display Modbus registers in a similar way to printf
 mbprint reads registers and bits from a Modbus TCP or Modbus RTU (serial)
 device and prints them using a printf-like pattern, once or continuously,
 as text, csv, json or InfluxDB line protocol.
EOF
DEBFILE="mbprint_${VERSION}_${ARCH}.deb"
dpkg-deb --root-owner-group -Zxz --build "$DEB" "$OUT/$DEBFILE" > /dev/null

# ---- .tar.gz
NAME="mbprint-$VERSION-linux-$MACHINE"
mkdir -p "$WORK/$NAME/man/man1"
cp "$BIN" "$WORK/$NAME/"
cp "$WORK/stage/usr/share/man/man1/mbprint.1" "$WORK/$NAME/man/man1/"
cp "$SRC/README.md" "$SRC/LICENSE" "$WORK/$NAME/"
tar --owner=0 --group=0 -C "$WORK" -czf "$OUT/$NAME.tar.gz" "$NAME"

# ---- checksums
(cd "$OUT" && sha256sum "$DEBFILE" "$NAME.tar.gz" > SHA256SUMS)

echo "version:  $VERSION"
echo "depends:  $DEPENDS"
ls -l "$OUT"
