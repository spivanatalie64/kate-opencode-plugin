#!/usr/bin/env bash
# Build the rpm on Fedora, in a container — same reason as
# packaging/build-deb-in-container.sh: the binary must be linked against the
# Qt/KF6 it will run against.
#
# RPM_NODEPS is deliberately NOT set here: the image has the -devel packages
# installed, so rpmbuild checks the spec's BuildRequires for real.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd "$here/.." && pwd)
img=kopc-kate-opencode-fedora:build
dist="$repo/packaging/dist"

if ! docker image inspect "$img" >/dev/null 2>&1; then
    echo "building image $img ..."
    docker build -t "$img" -f "$here/rpm/Dockerfile" "$here/rpm"
fi

mkdir -p "$dist"
docker run --rm \
    --user "$(id -u):$(id -g)" \
    -e HOME=/tmp \
    -e RPM_TOPDIR=/tmp/rpmbuild \
    -v "$repo:/src:ro" \
    -v "$dist:/src/packaging/dist" \
    -w /src \
    "$img" bash /src/packaging/rpm/build-rpm.sh
