// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.workspace.dbus as DBus

// Spectacle creates a dedicated status item when recording actually starts.
// Do not infer recording from the existence of a screencast, a screen picker,
// an open Spectacle window or an application with a similar translated title.
Item {
    id: root
    visible: false
    readonly property bool recording: !!matched && spectacle.registered && watcher.registered
    property string matched: ""
    property int revision: 0
    property var pending: []

    DBus.DBusServiceWatcher {
        id: spectacle
        busType: DBus.BusType.Session
        watchedService: "org.kde.Spectacle"
        onRegisteredChanged: root.refresh()
    }
    DBus.DBusServiceWatcher {
        id: watcher
        busType: DBus.BusType.Session
        watchedService: "org.kde.StatusNotifierWatcher"
        onRegisteredChanged: root.refresh()
    }
    DBus.SignalWatcher {
        busType: DBus.BusType.Session
        enabled: spectacle.registered && watcher.registered
        service: watcher.watchedService
        path: "/StatusNotifierWatcher"
        iface: watcher.watchedService
        function dbusStatusNotifierItemRegistered(item: string): void { root.refresh() }
        function dbusStatusNotifierItemUnregistered(item: string): void {
            if (item === root.matched) root.matched = ""
            root.refresh()
        }
        function dbusStatusNotifierHostRegistered(): void {}
        function dbusStatusNotifierHostUnregistered(): void {}
    }
    Component.onCompleted: refresh()

    function refresh(): void {
        ++revision
        if (!spectacle.registered || !watcher.registered) matched = ""
        else Qt.callLater(scan)
    }
    function call(service, path, iface, member, args) {
        const reply = DBus.SessionBus.asyncCall({service, path, iface, member, arguments: args})
        pending = [...pending, reply]
        return new Promise(resolve => {
            function finished() {
                const value = reply.isError ? null : reply.value
                root.pending = root.pending.filter(p => p !== reply)
                resolve(value)
            }
            if (reply.isFinished) finished()
            else reply.finished.connect(finished)
        })
    }
    function pid(name) {
        return call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                    "GetConnectionUnixProcessID", [name])
    }
    function read(service, path, iface, key) {
        return call(service, path, "org.freedesktop.DBus.Properties", "Get", [iface, key])
    }
    function scan(): void {
        if (!spectacle.registered || !watcher.registered) return
        const generation = revision
        const owner = watcher.watchedService
        Promise.all([pid(spectacle.watchedService),
            read(owner, "/StatusNotifierWatcher", owner, "RegisteredStatusNotifierItems")])
        .then(([process, entries]) => {
            if (generation !== revision || !process || !entries) return []
            // KF6 may use a second connection for the status item. Verify
            // both bus names belong to the same process, then read only
            // the three public status fields. No tooltip or image payload.
            const items = Array.from(entries).filter((entry, i, all) =>
                all.indexOf(entry) === i && entry.endsWith("/StatusNotifierItem"))
            return Promise.all(items.map(item => {
                const name = item.split("/")[0]
                return root.pid(name).then(id => {
                    if (generation !== root.revision || id !== process) return ""
                    return Promise.all(["Id", "Category", "Status"].map(key =>
                        root.read(name, "/StatusNotifierItem", "org.kde.StatusNotifierItem", key)))
                    .then(([label, category, status]) => String(label) === "Spectacle"
                        && String(category) === "SystemServices" && String(status) === "Active" ? item : "")
                })
            }))
        }).then(matches => {
            if (generation === root.revision) root.matched = matches.find(item => !!item) ?? ""
        })
    }
}
