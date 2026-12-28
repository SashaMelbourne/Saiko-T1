#!/bin/bash
set -euo pipefail
pkg=$(realpath "$1")
out=$(realpath -m "$2")
cd "$(dirname "$0")"
test -f "$pkg"
mkdir "$out"
install -m644 "$pkg" "$out/"
install -m755 setup.sh "$out/"
cp README.md "$out/"
bsdtar -xOf "$pkg" usr/share/licenses/saiko-t1-login/LICENSE.cutefish >"$out/LICENSE.cutefish"
bsdtar -xOf "$pkg" usr/share/licenses/saiko-t1-login/LICENSE.Inter >"$out/LICENSE.Inter"
(cd "$out"; sha256sum ./*.pkg.tar.zst >SHA256SUMS)
