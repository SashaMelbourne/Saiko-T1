#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
# The offscreen test must never activate real portals or settings services.
cat > "$tmp/bus.xml" <<'XML'
<busconfig>
  <type>session</type><listen>unix:tmpdir=/tmp</listen>
  <policy context="default"><allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/></policy>
</busconfig>
XML
for locale in ru_RU.UTF-8 en_US.UTF-8 de_DE.UTF-8; do
    echo "Control Center ($locale)"
    env -i "LANG=$locale" "PATH=$PATH" "HOME=$tmp" "XDG_RUNTIME_DIR=$tmp" \
        QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
        DBUS_SYSTEM_BUS_ADDRESS=unix:path=/missing \
        dbus-run-session --config-file="$tmp/bus.xml" -- /usr/lib/qt6/bin/qmltestrunner -input tst_controls.qml
done
