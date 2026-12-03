#!/usr/bin/env bash
# Build the .deb on Debian, in a container.
#
# This is not a convenience: an Arch-built .deb links against Qt 6.12 symbol
# versions that trixie (Qt 6.8) does not provide. dpkg installs it regardless —
# it only checks package names, not symbol versions — and Kate then fails to
# load it with "version `Qt_6.12' not found". So the compile happens here, on
# the distro the package is for.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd "$here/.." && pwd)
img=kopc-kate-opencode-debian:build
dist="$repo/packaging/dist"

if ! docker image inspect "$img" >/dev/null 2>&1; then
    echo "building image $img ..."
    docker build -t "$img" -f "$here/deb/Dockerfile" "$here/deb"
fi

mkdir -p "$dist"
# Repo read-only so a container running as the invoking user cannot leave
# root-owned litter in the working tree; only packaging/dist is writable.
docker run --rm \
    --user "$(id -u):$(id -g)" \
    -e HOME=/tmp \
    -v "$repo:/src:ro" \
    -v "$dist:/src/packaging/dist" \
    -w /src \
    "$img" bash /src/packaging/deb/build-deb.sh
