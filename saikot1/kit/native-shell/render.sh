#!/bin/bash
# Render the local Plasma assets at 125%, without connecting to a desktop session.
set -euo pipefail
cd "$(dirname "$0")"
project=$(realpath ../../..)
output=$(realpath -m ../examples/shell.png)
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
export HOME="$tmp/home" XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache"
export XDG_DATA_HOME="$tmp/data" XDG_RUNTIME_DIR="$tmp/run" QT_SCALE_FACTOR=1.25
export QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME=kde QT_QUICK_BACKEND=software
export DBUS_SESSION_BUS_ADDRESS="unix:path=$tmp/isolated"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_DATA_HOME/plasma/desktoptheme" "$XDG_RUNTIME_DIR" ../examples
chmod 700 "$XDG_RUNTIME_DIR"
cp -r "$project/saiko-t1-dock" "$XDG_DATA_HOME/plasma/desktoptheme/"
cp "$project/SaikoT1Dark.colors" "$XDG_CONFIG_HOME/kdeglobals"
sed -i '/^\[General\]/a font=Inter,10,-1,5,400,0,0,0,0,0,0,0,0,0,0,1,,0,0' "$XDG_CONFIG_HOME/kdeglobals"
printf '\n[Icons]\nTheme=breeze-dark\n' >> "$XDG_CONFIG_HOME/kdeglobals"
printf '[Theme]\nname=saiko-t1-dock\n' > "$XDG_CONFIG_HOME/plasmarc"
cp Shell.qml "$tmp/"
cp "$project/widgets/shared/CompactTip.qml" "$tmp/"
{ echo "var tokens = "; cat "$project/saikot1/tokens.json"; } > "$tmp/Tokens.js"
mkdir "$tmp/icons"
for group in apps devices; do cp -a "$project/Saiko-T1-Dark/64x64/$group" "$tmp/icons/"; done
cd "$tmp"
timeout 8s qml6 --quit-after 4000 Shell.qml
install -m 644 screen.png "$output"
