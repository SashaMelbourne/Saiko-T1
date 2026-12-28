#!/bin/bash
# Real KWin test. Keep all output changes, shortcuts and mock services in
# an isolated compositor with its own home, runtime directory and D-Bus.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir -m 700 "$tmp/home" "$tmp/run"
printf 'test:x:%s:%s:Test:/test/home:/bin/bash\n' "$(id -u)" "$(id -g)" > "$tmp/passwd"
printf 'test:x:%s:\n' "$(id -g)" > "$tmp/group"
sed 's/__REMEMBER__/true/g;s/__SHORTCUTS__/true/g' desktop/windows.js > "$tmp/windows.js"
cat > "$tmp/bus.xml" <<'XML'
<busconfig><type>session</type><listen>unix:tmpdir=/tmp</listen>
<policy context="default"><allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/></policy>
</busconfig>
XML
cat > "$tmp/mock.py" <<'PY'
import os
assert os.environ["XDG_RUNTIME_DIR"] == "/test/run"
import dbus, dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
DBusGMainLoop(set_as_default=True)
name = dbus.service.BusName("org.saiko.T1", dbus.SessionBus(), do_not_queue=True)
class Mock(dbus.service.Object):
    @dbus.service.method("org.saiko.T1", in_signature="b", out_signature="")
    def Fullscreen(self, on):
        print(int(on), flush=True)
service = Mock(name, "/SaikoT1")
GLib.MainLoop().run()
PY
cat > "$tmp/window.qml" <<'QML'
import QtQuick
Window { title: "SaikoT1Test"; width: 380; height: 245; visible: true }
QML
cat > "$tmp/probe.js" <<'JS'
const w = workspace.activeWindow;
registerShortcut("SaikoT1Report", "Report", "", () => {
    const g = w.frameGeometry;
    print("SAIKOT1_WINDOW", w.output.name, Math.round(g.x), Math.round(g.y),
          Math.round(g.width), Math.round(g.height), w.fullScreen);
});
registerShortcut("SaikoT1Place", "Place", "", () => {
    w.frameGeometry = {x:121,y:107,width:331,height:338};
});
registerShortcut("SaikoT1Shift", "Shift", "", () => {
    w.frameGeometry = {x:276,y:56,width:426,height:283};
});
registerShortcut("SaikoT1Full", "Full", "", () => workspace.slotWindowFullScreen());
JS
cat > "$tmp/client" <<'SH'
#!/bin/bash
set -euo pipefail
test "$WAYLAND_DISPLAY" = saikot1-isolated
test "$XDG_RUNTIME_DIR" = /test/run
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software
load_script() {
    local id
    id=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "/test/$1.js" "$1")
    test "$id" -ge 0
    qdbus6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run
}
invoke() {
    qdbus6 org.kde.kglobalaccel /component/kwin invokeShortcut "SaikoT1$1"
    sleep .25
}
python3 -B /test/mock.py >/test/full &
sleep .25
kscreen-doctor output.Virtual-0.position.0,0 output.Virtual-1.position.0,900
sleep .35
qml6 /test/window.qml &
sleep .65
load_script probe
load_script windows
invoke MoveUp
invoke Place
invoke Report
invoke MoveDown
invoke Report
invoke Full
invoke Report
invoke Full
invoke Report
kscreen-doctor output.Virtual-1.disable
sleep .45
invoke Report
# An application layout change on the remaining output prevents KWin's
# native exact-geometry restore. Exercise the script's fallback at 125%.
invoke Shift
invoke Report
kscreen-doctor output.Virtual-1.enable output.Virtual-1.position.0,900 output.Virtual-1.scale.1.25
sleep .65
invoke Report
invoke MoveUp
invoke Report
invoke MoveDown
invoke Report
qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript windows
touch /test/finished
SH
chmod +x "$tmp/client"
if ! bwrap --unshare-all --die-with-parent --new-session --clearenv \
    --ro-bind /usr /usr --symlink usr/lib /lib --symlink usr/lib /lib64 --symlink usr/bin /bin \
    --ro-bind /etc/fonts /etc/fonts --ro-bind /etc/xdg /etc/xdg --dev /dev --proc /proc --tmpfs /tmp \
    --ro-bind "$tmp/passwd" /etc/passwd --ro-bind "$tmp/group" /etc/group \
    --bind "$tmp" /test --chdir /test --setenv PATH /usr/bin --setenv HOME /test/home \
    --setenv USER test --setenv LANG C.UTF-8 --setenv XDG_CURRENT_DESKTOP KDE --setenv KDE_SESSION_VERSION 6 \
    --setenv XDG_SESSION_TYPE wayland --setenv XDG_RUNTIME_DIR /test/run \
    --setenv DBUS_SYSTEM_BUS_ADDRESS unix:path=/no-system --setenv LIBGL_ALWAYS_SOFTWARE 1 \
    --setenv LP_NUM_THREADS 3 --setenv QT_FORCE_STDERR_LOGGING 1 \
    -- dbus-run-session --config-file=/test/bus.xml -- timeout 28 kwin_wayland \
    --virtual --width 1360 --height 900 --output-count 2 --socket saikot1-isolated \
    --no-lockscreen --exit-with-session /test/client >"$tmp/log" 2>&1 || [ ! -f "$tmp/finished" ]; then
    cat "$tmp/log" >&2
    exit 1
fi
python3 -B - "$tmp" <<'PY'
from pathlib import Path
import sys
tmp=Path(sys.argv[1])
log=(tmp/"log").read_text()
assert "TypeError" not in log and "ReferenceError" not in log, log
states=[line.split("SAIKOT1_WINDOW ")[1].split() for line in log.splitlines() if "SAIKOT1_WINDOW " in line]
assert [s[0] for s in states] == ["Virtual-"+c for c in "011100101"], log
assert states[0][1:] == ["121","107","331","338","false"], states
assert states[1][1:] == ["121","1007","331","338","false"], states
assert states[2][-1] == "true" and states[3][-1] == "false", states
assert states[5][1:3] == ["276","56"], states
assert all(abs(int(a)-b)<=2 for a,b in zip(states[6][1:5],(97,986,331,338))), states
assert (tmp/"full").read_text().split()[:3] == ["0","1","0"], log
print("PASS: KWin vertical shortcuts, fullscreen signals, unplug and restore at 125%")
PY
