pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.workspace.dbus as DBus

// Loaded only by installed Saiko live scenes. No service means normal playback.
QtObject {
    id: gate
    readonly property string name: "org.saiko.T1"
    property bool requested: false
    readonly property bool paused: watcher.registered && requested
    function update(input: var): void {
        try {
            const state = JSON.parse(input?.value ?? input ?? "{}")
            requested = state.enabled === true && state.pauseActive === true
        } catch (error) {
            requested = false
        }
    }
    function refresh(): void {
        if (watcher.registered) state.updateAll()
    }
    property DBus.DBusServiceWatcher watcher: DBus.DBusServiceWatcher {
        busType: DBus.BusType.Session
        watchedService: gate.name
        onRegisteredChanged: {
            gate.requested = false
            if (registered) Qt.callLater(gate.refresh)
        }
    }
    property DBus.Properties state: DBus.Properties {
        busType: DBus.BusType.Session
        service: gate.watcher.registered ? gate.name : ""
        path: "/SaikoT1"
        iface: gate.name
        onRefreshed: gate.update(properties?.State)
        onPropertiesChanged: (iface, changed, invalidated) => {
            if (iface !== gate.name) return
            if (changed.State !== undefined) gate.update(changed.State)
            else if (invalidated?.includes("State")) {
                gate.requested = false
                gate.refresh()
            }
        }
    }
}
