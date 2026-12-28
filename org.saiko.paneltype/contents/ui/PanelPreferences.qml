pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.workspace.dbus as DBus

// D-Bus changes are pushed. A missing controller leaves the standalone
// Saiko T1 helpers functional without waking up to poll an absent service.
QtObject {
    id: prefs
    readonly property string service: "org.saiko.T1"
    property var values: ({})
    function update(input: var): void {
        const raw = input?.value ?? input
        if (!raw) return
        try {
            const next = JSON.parse(String(raw))
            if (next && typeof next === "object") values = next
        } catch (error) {
            // Keep the last complete snapshot when a service is being replaced.
        }
    }
    property DBus.DBusServiceWatcher watcher: DBus.DBusServiceWatcher {
        busType: DBus.BusType.Session
        watchedService: prefs.service
        onRegisteredChanged: {
            if (registered) Qt.callLater(prefs.refresh)
            else prefs.values = ({})
        }
    }
    function refresh(): void {
        if (watcher.registered) state.updateAll()
    }
    property DBus.Properties state: DBus.Properties {
        busType: DBus.BusType.Session
        service: prefs.watcher.registered ? prefs.service : ""
        path: "/SaikoT1"
        iface: prefs.service
        onRefreshed: prefs.update(properties?.State)
        onPropertiesChanged: (iface, changed) => {
            if (iface === prefs.service && changed.State !== undefined)
                prefs.update(changed.State)
        }
    }
}
