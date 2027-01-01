// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.workspace.dbus as DBus

// Read exactly two fields. Never start, subscribe globally, or change a unit.
Item {
    id: root
    visible: false
    readonly property string bus: "org.freedesktop.systemd1"
    readonly property string unit: "/org/freedesktop/systemd1/unit/saiko_2dfortnite_2d4800_2eservice"
    readonly property string props: "org.freedesktop.DBus.Properties"
    property int serial: 0
    property var pending: []
    property string phase: "unknown"
    function read(scope, key) {
        const reply = DBus.SystemBus.asyncCall({service: bus, path: unit, iface: props,
            member: "Get", arguments: [bus + "." + scope, key]})
        pending = [...pending, reply]
        return new Promise(resolve => {
            function finish() {
                const value = reply.isError ? null : reply.value
                root.pending = root.pending.filter(p => p !== reply)
                resolve(String(value?.value ?? value ?? ""))
            }
            if (reply.isFinished) finish()
            else reply.finished.connect(finish)
        })
    }
    function refresh(): void {
        const generation = ++serial
        if (!owner.registered) { phase = "unknown"; return }
        Promise.all([read("Unit", "ActiveState"), read("Service", "StatusText")])
            .then(([active, text]) => {
                if (generation !== root.serial) return
                root.phase = active !== "active" ? "unknown"
                    : /^Fortnite · P ≤ 4,8 ГГц · изменено (?:[0-9]|1[0-6]) из 16$/.test(text) ? "capped"
                    : text === "Ожидание Fortnite" ? "ready" : "unknown"
            })
    }
    DBus.DBusServiceWatcher {
        id: owner
        busType: DBus.BusType.System
        watchedService: root.bus
        onRegisteredChanged: Qt.callLater(root.refresh)
    }
    DBus.SignalWatcher {
        busType: DBus.BusType.System
        service: root.bus
        path: root.unit
        iface: root.props
        enabled: owner.registered
        function dbusPropertiesChanged(scope: string, values: var, invalidated: var): void {
            if (scope === root.bus + ".Unit" || scope === root.bus + ".Service")
                Qt.callLater(root.refresh)
        }
    }
    Component.onCompleted: Qt.callLater(refresh)
}
