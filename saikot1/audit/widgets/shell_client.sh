#!/bin/bash
set -euo pipefail
test "$WAYLAND_DISPLAY" = saikot1-shell-test
test "$XDG_RUNTIME_DIR" = /test/run
test ! -e /dev/dri
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software QSG_RENDER_LOOP=basic
export QT_WAYLAND_FRAME_CALLBACK_TIMEOUT=100
kscreen-doctor output.Virtual-0.scale.1.25
kbuildsycoca6 --noincremental >/test/cache.log 2>&1
/usr/lib/kactivitymanagerd >/test/activity.log 2>&1 &
wait_service() {
    for _ in {1..50}; do
        if qdbus6 "$1" "$2" 2>/dev/null | grep -q "$3"; then return; fi
        sleep .2
    done
    echo "Missing isolated service $1" >&2
    exit 1
}
wait_service org.kde.ActivityManager /ActivityManager/Activities CurrentActivity
python3 -B shell_fixture.py panels
QT_QPA_GENERIC_PLUGINS=capture plasmashell --no-respawn >/test/plasma.log 2>&1 &
shellpid=$!
trap 'kill "$shellpid" 2>/dev/null || true' EXIT
wait_service org.kde.plasmashell /PlasmaShell evaluateScript
sleep 1
cat > /test/app.qml <<'QML'
import QtQuick
Window { title: "Наброски"; visible: true; width: 300; height: 160; color: "#b2b5b7" }
QML
qml6 /test/app.qml >/test/qml.log 2>&1 &
wait_service org.kde.klipper /klipper setClipboardContents
sleep 1
qdbus6 org.kde.klipper /klipper setClipboardContents "Тестовая строка"
test "$(qdbus6 org.kde.klipper /klipper getClipboardContents)" = "Тестовая строка"
python3 -B shell_fixture.py input >/test/ime.log 2>&1 &
qdbus6 org.kde.keyboard /Layouts setLayout 1
sleep 2
touch /test/request
for _ in {1..30}; do
    if test -f /test/probe.json; then exit 0; fi
    sleep .2
done
exit 1
