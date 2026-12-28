pragma ComponentBehavior: Bound
import QtQuick
import org.kde.bluezqt as Bluez

Item {
    id: devices
    signal notice(string title, string icon, string art)
    property var known: []
    property string pending: ""
    function scan(announce: bool): void {
        const ids = []
        for (const device of Bluez.Manager.connectedDevices) {
            if (!device?.ubi) continue
            ids.push(device.ubi)
            if (announce && !known.includes(device.ubi)) {
                pending = device.ubi
                settle.restart()
            }
        }
        known = ids
    }
    Connections {
        target: Bluez.Manager
        function onConnectedDevicesChanged() { devices.scan(!startup.running) }
    }
    Timer {
        id: startup
        interval: 1500
        running: true
        onTriggered: devices.scan(false)
    }
    Timer {
        id: settle
        interval: 850 // A battery service is often advertised after connection.
        onTriggered: {
            const device = Array.from(Bluez.Manager.connectedDevices).find(d => d.ubi === devices.pending)
            if (!device) return
            const charge = device.battery?.percentage ?? -1
            // BluezQt's friendlyName may append the factory model in
            // parentheses even when the owner has given a shorter alias.
            const name = device.name || device.friendlyName || "Bluetooth"
            const icon = String(device.icon ?? "").startsWith("audio-") ? "audio-headphones-symbolic" : "bluetooth-active-symbolic"
            devices.notice(name + (charge >= 0 && charge <= 100 ? "  ·  " + charge + " %" : ""), icon, "")
        }
    }
}
