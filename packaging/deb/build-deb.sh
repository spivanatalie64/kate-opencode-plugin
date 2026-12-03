#!/usr/bin/env bash
# Build the .deb from the same source tarball the Arch and rpm recipes use.
#
# The install prefix is Debian's Qt plugin directory,
# /usr/lib/x86_64-linux-gnu/qt6/plugins — confirmed against the trixie package
# contents index, where Debian's own kate package ships katebuildplugin.so. This
# host is Arch, so GNUInstallDirs would guess plain "lib" and the plugin would
# land where Kate never looks; the triple is passed in explicitly for that
# reason.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd "$here/../.." && pwd)
pkgname=kate-opencode-plugin
debrel=1
debarch=amd64
qtplugdir=lib/x86_64-linux-gnu/qt6/plugins/kf6/ktexteditor

pkgver=$(sed -n 's/^project(kateopencodeplugin VERSION \([0-9][0-9.]*\).*/\1/p' "$repo/CMakeLists.txt")
tarball="$here/../dist/$pkgname-$pkgver.tar.gz"
if [ ! -f "$tarball" ]; then
    "$here/../mkdist.sh"
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/kopc-deb.XXXXXX")
trap 'rm -rf "$work"' EXIT

tar -xzf "$tarball" -C "$work"
src="$work/$pkgname-$pkgver"

cmake -S "$src" -B "$src/build" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR=lib/x86_64-linux-gnu
cmake --build "$src/build" -j"$(nproc)"

root="$work/root"
DESTDIR="$root" cmake --install "$src/build"

so="$root/usr/$qtplugdir/kateopencodeplugin.so"
if [ ! -f "$so" ]; then
    echo "deb: plugin was not staged where Debian's Kate scans: $so" >&2
    exit 1
fi

# Depends are read back off the binary rather than typed into the control file:
# every DT_NEEDED soname has to resolve through shlibs.map or the build stops,
# so the control file cannot drift away from what the .so actually links.
deps_list=()
while read -r soname; do
    pkg=$(awk -v s="$soname" 'NF == 2 && $1 == s { print $2 }' "$here/shlibs.map")
    if [ -z "$pkg" ]; then
        echo "deb: no Debian package mapped for $soname (see packaging/deb/shlibs.map)" >&2
        exit 1
    fi
    deps_list+=("$pkg")
done < <(readelf -d "$so" | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p' | sort -u)
# paste -d cycles its delimiter list per separator, so a single -d', ' would
# alternate comma and space; join with commas first, then space them out.
deps=$(printf '%s\n' "${deps_list[@]}" | awk '!seen[$0]++' | paste -sd, - | sed 's/,/, /g')

# Installed-Size is measured before DEBIAN/ exists so it describes the files
# that end up on the user's disk, not the control directory.
size=$(du -sk "$root" | cut -f1)
mkdir -p "$root/DEBIAN"
sed -e "s|@VERSION@|$pkgver-$debrel|" \
    -e "s|@DEPENDS@|$deps|" \
    -e "s|@SIZE@|$size|" \
    "$here/control" > "$root/DEBIAN/control"
chmod 644 "$root/DEBIAN/control"

out="$here/../dist/${pkgname}_${pkgver}-${debrel}_${debarch}.deb"
# --root-owner-group instead of fakeroot: the tarball is produced by git as the
# invoking user, and dpkg-deb can stamp the archive ownership itself.
dpkg-deb --build --root-owner-group "$root" "$out"

echo "--- $out ---"
dpkg-deb --info "$out"
echo "--- contents ---"
dpkg-deb --contents "$out"
