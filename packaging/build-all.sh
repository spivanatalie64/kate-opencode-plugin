#!/usr/bin/env bash
# Build all three packages from one source tarball, into packaging/dist/.
#
# Arch builds natively; the deb and rpm build on their own distros in
# containers, because a package has to be linked against the Qt/KF6 it runs
# against (see packaging/README.md).
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

# dist/ is a build output directory, gitignored and fully regenerated here.
# Clearing it first matters: an earlier attempt cross-built the rpm on Arch,
# and leaving that artifact beside the Fedora-built one would make the wrong
# file look like the answer.
rm -rf "$here/dist"
mkdir -p "$here/dist"

"$here/mkdist.sh"
"$here/build-arch.sh"
"$here/build-deb-in-container.sh"
"$here/build-rpm-in-container.sh"

echo
echo "=== packaging/dist ==="
ls -la "$here/dist"
echo
echo "=== sha256 ==="
sha256sum "$here/dist"/*.pkg.tar.zst "$here/dist"/*.deb "$here/dist"/*.rpm 2>/dev/null
