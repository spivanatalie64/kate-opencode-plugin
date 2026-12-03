#!/usr/bin/env bash
# Produce the source tarball that all three packaging recipes build from.
#
# packaging/ is deliberately excluded from the archive. arch/PKGBUILD pins a
# sha256 for this file, and a tarball that contained packaging/ would change
# every time that checksum was edited — the two could never agree. Packaging
# belongs in the repository, not in the release source.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd "$here/.." && pwd)

pkgname=kate-opencode-plugin
# CMakeLists.txt is the single source of truth for the version; reading it here
# keeps the tarball name from drifting away from the plugin metadata.
pkgver=$(sed -n 's/^project(kateopencodeplugin VERSION \([0-9][0-9.]*\).*/\1/p' "$repo/CMakeLists.txt")
if [ -z "$pkgver" ]; then
    echo "mkdist: could not read the version out of CMakeLists.txt" >&2
    exit 1
fi

outdir="$here/dist"
mkdir -p "$outdir"
tarball="$outdir/$pkgname-$pkgver.tar.gz"

# git archive, not tar(1): it only sees tracked files, so build/ and dist/
# can never leak into a release, and the output is byte-for-byte reproducible
# for a given tree (verified — two runs minutes apart hash identically).
git -C "$repo" archive --format=tar.gz --prefix="$pkgname-$pkgver/" \
    -o "$tarball" HEAD -- . ':(exclude)packaging'

sha256sum "$tarball"
