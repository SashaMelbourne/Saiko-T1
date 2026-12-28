#!/usr/bin/env bash
# Run only in a fresh temporary profile. Keep captures and logs there.
set -eu
src=$(cd "$(dirname "$0")" && pwd)
base=$(cd "$src/../../../.." && pwd)
work=$(mktemp -d "${XDG_CACHE_HOME:-$HOME/.cache}"/saikot1-fonts.XXXXXX)
runtime=$(mktemp -d /tmp/saikot1-fonts.XXXXXX)
echo "$work"
cp "$src"/{probe.cpp,fontprobe.json,compile.sh,client.sh,clock.sh} "$work/"
cd "$work"
bash compile.sh
inter=$(fc-match -f '%{file}' Inter)
mkdir -p home/.local/share/fonts
if [[ $inter == "$HOME"/* ]];then cp -r "$(dirname "$inter")" home/.local/share/fonts/Inter;fi
export HOME=$PWD/home XDG_CONFIG_HOME=$PWD/home/.config XDG_DATA_HOME=$PWD/home/.local/share XDG_RUNTIME_DIR="$runtime" XDG_CACHE_HOME=$PWD/home/.cache XDG_STATE_HOME=$PWD/home/.local/state XDG_DATA_DIRS=/usr/local/share:/usr/share
export DBUS_SYSTEM_BUS_ADDRESS=unix:path=$PWD/no-system QT_FORCE_STDERR_LOGGING=1 LIBGL_ALWAYS_SOFTWARE=1 XDG_CURRENT_DESKTOP=KDE
export XDG_CONFIG_DIRS=$XDG_CONFIG_HOME/kdedefaults:/etc/xdg
unset WAYLAND_DISPLAY DISPLAY XAUTHORITY KDE_FULL_SESSION SESSION_MANAGER SSH_AUTH_SOCK QT_STYLE_OVERRIDE DBUS_SESSION_BUS_ADDRESS
export QT_PLUGIN_PATH="$HOME/.local/lib/qt6/plugins:/usr/lib/qt6/plugins"
mkdir -p -m700 "$HOME" "$XDG_CONFIG_HOME"/kdedefaults "$XDG_DATA_HOME" "$XDG_RUNTIME_DIR" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
export ASSETS="$base" QT_QPA_PLATFORMTHEME=kde
export LANG=ru_RU.UTF-8 LANGUAGE=ru_RU LC_ALL=ru_RU.UTF-8
test "$HOME" = "$PWD/home"
python3 -B - "$base" <<'PY'
import os,sys
from pathlib import Path
sys.path.insert(0,str(Path(sys.argv[1])/"saikot1"))
import install as i
assert i.HOME==Path.cwd()/"home"
i.install_assets()
PY
export PRIVATE_DIR="$PWD"
kwriteconfig6 --file kdeglobals --group General --key font "DejaVu Sans,14,-1,5,400,0,0,0,0,0,0,0,0,0,0,1,,0,0"
for phase in results restart;do
    export phase
    timeout 480 dbus-run-session -- kwin_wayland --virtual --width 1920 --height 1080 \
        --socket private-saikot1 --no-lockscreen --no-global-shortcuts \
        --exit-with-session "$PWD/client.sh" >"kwin-$phase.log" 2>&1
    test -e "$phase.complete"
done
python3 "$src/check.py" "$work" >"$work/measurements.tsv"
echo "$work/measurements.tsv"
