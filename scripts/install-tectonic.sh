#!/usr/bin/env bash
# Install Tectonic, the LaTeX engine that builds the user guide (scripts/create-user-doc.sh),
# into /usr/local/bin. Used by the CI workflows on Linux x86_64; the musl build is statically
# linked, so it does not depend on the Ubuntu version.
set -eu

VERSION=0.16.9
TARBALL="tectonic-$VERSION-x86_64-unknown-linux-musl.tar.gz"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

cd "$TMP"
curl -fL -o "$TARBALL" "https://github.com/tectonic-typesetting/tectonic/releases/download/tectonic%40$VERSION/$TARBALL"
tar -xzf "$TARBALL"
sudo mv tectonic /usr/local/bin/
