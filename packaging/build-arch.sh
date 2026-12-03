#!/usr/bin/env bash
# Build the Arch package. makepkg looks for the source tarball in SRCDEST (or
# next to the PKGBUILD), so point it at packaging/dist where mkdist.sh wrote it
# and let PKGDEST collect the result in the same place as the other two.
#
# The Arch package is built natively on Arch. The deb and rpm are not built
# here: see packaging/README.md — this host's Qt 6.12 symbol versions do not
# exist on trixie or Fedora, so a cross-built package installs nowhere.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
pkgname=kate-opencode-plugin

pkgver=$(sed -n 's/^project(kateopencodeplugin VERSION \([0-9][0-9.]*\).*/\1/p' "$here/../CMakeLists.txt")
if [ ! -f "$here/dist/$pkgname-$pkgver.tar.gz" ]; then
    "$here/mkdist.sh"
fi

cd "$here/arch"
SRCDEST="$here/dist" PKGDEST="$here/dist" makepkg --clean --force

echo "--- artifacts ---"
ls -la "$here/dist"/*.pkg.tar.zst
echo "--- contents ---"
tar -tf "$here/dist"/*.pkg.tar.zst
