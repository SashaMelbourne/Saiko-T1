#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
umask 077
src="$(cd -- "$(dirname -- "$0")" && pwd -P)"
cache="${XDG_CACHE_HOME:-$HOME/.cache}/saiko-t1/clock-studio"
mkdir -p "$cache"
# Keep the preview completely separate from the greeter and its package.
(
  flock 9
  if [[ ! -x "$cache/studio" || "$src/main.cpp" -nt "$cache/studio" ]]; then
    /usr/lib/qt6/moc "$src/main.cpp" -o "$cache/main.moc"
    g++ -std=c++20 -O1 -fPIC -I"$cache" "$src/main.cpp" -o "$cache/studio.tmp" \
      $(pkg-config --cflags --libs Qt6Widgets Qt6Quick Qt6QuickControls2)
    mv "$cache/studio.tmp" "$cache/studio"
  fi
  python3 "$src/prepare.py" "$cache"
) 9>"$cache/build.lock"
exec "$cache/studio" "$src" "$@"
