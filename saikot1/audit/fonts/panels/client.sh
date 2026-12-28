#!/bin/bash
set -eu
test "$WAYLAND_DISPLAY" = "private-saikot1"
test "$HOME" = "$PWD/home" && test "$PWD" = "$PRIVATE_DIR"
[[ $XDG_RUNTIME_DIR == /tmp/saikot1-fonts.* ]]
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software
dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM QT_QUICK_BACKEND
sleep .3
kscreen-doctor output.1.scale.1.25 >scale
sleep .2
kbuildsycoca6 --noincremental >cache.log 2>&1
/usr/lib/kactivitymanagerd >activity.log 2>&1 &
sleep .25
launch() {
QT_PLUGIN_PATH="$PWD:$QT_PLUGIN_PATH" plasmashell -plugin fontprobe --no-respawn >app.log 2>&1 &
shellpid=$!
trap 'kill "$shellpid" 2>/dev/null || true' EXIT
function js() { qdbus6 org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.evaluateScript "$1"; }
for i in {1..70}; do
  if js 'print(panels().length)' 2>/dev/null|grep -q -E '^[1-9]';then break;fi
  sleep .2
done
sleep 1
}
launch
set -eu
runtime="$XDG_DATA_HOME/saiko-t1"
mode() {
    case $1 in dark) folder=Тёмные;; light) folder=Светлые;; esac
    wallpaper=("$ASSETS"/wallpapers/Still/4K/"$folder"/"$2"*.png)
    plasma-apply-wallpaperimage "${wallpaper[0]}"
    plasma-apply-lookandfeel --keep-auto --apply "org.saiko.t1.$1"
    sleep .8
    python3 -B "$runtime/profile_switch.py"
}
js 'var p=panels()[0];var w=p.widgets().find(w=>w.type==="org.kde.plasma.icontasks");w.currentConfigGroup=["General"]; w.writeConfig("launchers", ["org.kde.dolphin","firefox","org.kde.konsole","org.kde.kate","org.telegram.desktop","spotify-launcher","org.kde.gwenview","systemsettings"].map(k=>"applications:"+k+".desktop")); w.reloadConfig()'
test "$HOME" = "$PWD/home"
setfont(){
    local v="$1,$2,-1,5,400,0,0,0,0,0,0,0,0,0,0,1,,0,0"
    kwriteconfig6 --file kdeglobals --group General --key font "$v"
    dbus-send --session --type=signal /KGlobalSettings org.kde.KGlobalSettings.notifyChange int32:2 int32:0
    dbus-send --session --type=signal /KDEPlatformTheme org.kde.KDEPlatformTheme.refreshFonts
}
measure(){
    local r="$XDG_RUNTIME_DIR"
    touch "$r/measure"
    for i in {1..100}; do test -f "$r/fonts.json" && break; sleep .05; done
    mv "$r/fonts.json" "$1.json"
}
if [[ $phase == results ]];then
mkdir -p results
for tone in light dark;do
    mode "$tone" 04
    sleep 1
    for scale in 1.25 1.5 1 2;do
        kscreen-doctor output.1.scale."$scale" >/dev/null
        sleep 1.2
        for size in 10 12 14;do
            for face in 'Inter' 'Noto Sans' 'Adwaita Sans' 'Cantarell' 'DejaVu Sans' 'Liberation Sans';do
                if [[ $size == 14 ]] && [[ "$face" != Inter && "$face" != 'DejaVu Sans' ]];then continue;fi
                if [[ $scale == 1 || $scale == 2 ]] && [[ "$face $size" != "Inter 10" && "$face $size" != "DejaVu Sans 14" ]]; then continue;fi
                setfont "$face" "$size"
                path="results/$tone-$scale-${face// /_}-$size"
                for attempt in 1 2 3;do
                    sleep .42
                    measure "$path"
                    if jq -e --arg face "$face" --argjson size "$size" --argjson scale "$scale" '
                        .system.family==$face and .system.pt==$size and (.panels|length)==4 and
                        all(.panels[]; .dpr==$scale) and ([.panels[].labels[]]|length)>=9' "$path.json" >/dev/null;then break;fi
                done
                echo "$path $(jq -c '.system' "$path.json")"
                if [[ $scale == 1.25 ]] || [[ "$face $size" == "DejaVu Sans 14" ]];then
                    spectacle -b -n -m -o "$PWD/screen.png" >>screen.log 2>&1
                    ffmpeg -y -loglevel error -i screen.png -vf "crop=iw:112:0:0" -frames:v 1 "$path.png"
                fi
            done
        done
    done
done
else
mkdir -p restart
for tone in dark light; do
    mode "$tone" 04
    sleep 1
    for size in 10 12 14; do
        for face in 'Inter' 'Noto Sans' 'Adwaita Sans' 'Cantarell' 'DejaVu Sans' 'Liberation Sans'; do
            if [[ $size == 14 ]] && [[ "$face" != Inter && "$face" != 'DejaVu Sans' ]];then continue;fi
            path="restart/$tone-1.25-${face// /_}-$size"
            kill "$shellpid" 2>/dev/null || true
            wait "$shellpid" || true
            setfont "$face" "$size"
            launch
            for attempt in 1 2 3; do
                measure "$path"
                if jq -e --arg face "$face" --argjson size "$size" '
                    .system.family==$face and .system.pt==$size and (.panels|length)==4 and
                    all(.panels[]; .dpr==1.25) and ([.panels[].labels[]]|length)>=9' "$path.json" >/dev/null;then break;fi
                sleep .4
            done
            echo "$path $(jq -c '[.system, (.panels[].labels[]|select(.clockMax)|.family,.clockMin,.clockMax)]' "$path.json")"
            spectacle -b -n -m -o "$PWD/screen.png" >>screen.log 2>&1
            ffmpeg -y -loglevel error -i screen.png -vf "crop=iw:86:0:0" -frames:v 1 "$path.png"
        done
    done
done
fi
if [[ $phase == restart ]];then source ./clock.sh;fi
touch "$phase.complete"
