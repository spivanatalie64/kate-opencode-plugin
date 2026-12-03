#!/usr/bin/env bash
# Build the rpm from the same source tarball the Arch and deb recipes use.
#
# rpmbuild verifies BuildRequires unless RPM_NODEPS=1. On a host with no rpm
# database (Arch) every one of them would fail a check that means nothing, so
# that host sets RPM_NODEPS=1; on Fedora the names get checked for real. The
# spec's names follow Fedora's Qt6/KF6 -devel packaging either way.
#
# RPM_TOPDIR moves the rpmbuild tree out of the repository, which is what the
# container builds do — they mount the repo read-only.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd "$here/../.." && pwd)
pkgname=kate-opencode-plugin

pkgver=$(sed -n 's/^project(kateopencodeplugin VERSION \([0-9][0-9.]*\).*/\1/p' "$repo/CMakeLists.txt")
tarball="$here/../dist/$pkgname-$pkgver.tar.gz"
if [ ! -f "$tarball" ]; then
    "$here/../mkdist.sh"
fi

top="${RPM_TOPDIR:-$here/rpmbuild}"
rm -rf "$top"
mkdir -p "$top"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}

cp -f "$tarball" "$top/SOURCES/"
cp -f "$here/kate-opencode-plugin.spec" "$top/SPECS/"

deps_flag=()
if [ "${RPM_NODEPS:-0}" = "1" ]; then
    deps_flag=(--nodeps)
fi

rpmbuild \
    --define "_topdir $top" \
    "${deps_flag[@]}" \
    -ba "$top/SPECS/kate-opencode-plugin.spec"

mkdir -p "$here/../dist"
find "$top/RPMS" -name '*.rpm' -exec cp -f {} "$here/../dist/" \;
find "$top/SRPMS" -name '*.src.rpm' -exec cp -f {} "$here/../dist/" \;

binrpm=$(find "$here/../dist" -name "$pkgname-$pkgver-1.*.x86_64.rpm" | head -1)
srcrpm=$(find "$here/../dist" -name "$pkgname-$pkgver-1.*.src.rpm" | head -1)

echo "--- binary: $(basename "$binrpm") ---"
rpm -qpi "$binrpm"
echo "--- contents ---"
rpm -qpl "$binrpm"
echo "--- automatic runtime requires ---"
# Only the binary rpm: the src.rpm would mix its BuildRequires into the list.
rpm -qp --requires "$binrpm"
echo "--- source rpm: $(basename "$srcrpm") ---"
rpm -qpl "$srcrpm"
