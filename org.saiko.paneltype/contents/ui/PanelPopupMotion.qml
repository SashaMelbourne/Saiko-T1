pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.workspace.dbus as DBus

// Standard panel applets create their full representation lazily. Bind the
// window as soon as Plasma attaches it, before the first Wayland commit.
Instantiator {
    id: motion
    property var host: null
    property var standalone: null

    // An independent panel (e.g. the game statistics strip) can lack
    // paneltype. Only then let its own Saiko applet supply the bindings.
    readonly property var panel: standalone?.plasmoid?.containment ?? null
    property Loader profile: Loader {
        active: motion.panel?.pluginName === "org.kde.panel"
            && !Array.from(motion.panel.applets ?? []).some(a => a?.pluginName === "org.saiko.paneltype")
        sourceComponent: DBus.Properties {
            id: prefs
            service: "org.saiko.T1"
            path: "/SaikoT1"
            iface: service
            property DBus.DBusServiceWatcher owner: DBus.DBusServiceWatcher {
                watchedService: prefs.service
                onRegisteredChanged: if (registered) prefs.updateAll()
            }
            readonly property bool enabled: {
                if (!owner.registered) return false
                const state = properties?.State
                try { return JSON.parse(state?.value ?? state ?? "{}").enabled === true }
                catch (_) { return false }
            }
        }
    }
    readonly property var preferences: profile.item

    // Kickoff and the shared tray popup already have their own bindings in
    // PopupStyle. Do not visit their children, task previews or inline controls.
    model: standalone ? (standalone.plasmoid ? [standalone.plasmoid] : [])
        : Array.from(host?.plasmoid?.applets ?? []).filter(a => a && ![
        "org.kde.plasma.kickoff", "org.kde.plasma.systemtray",
        "org.kde.plasma.icontasks", "org.kde.plasma.taskmanager",
        "org.saiko.paneltype", "org.saiko.trayicons"
    ].includes(a.pluginName))
    delegate: QtObject {
        id: entry
        required property var modelData
        readonly property var item: motion.standalone ?? (modelData ? motion.host?.itemFor(modelData) : null)
        readonly property var window: item?.fullRepresentationItem?.Window.window ?? null
        // Instantiator defers delegate deletion. Release both bindings before
        // a newly attached panel helper can take ownership of the same popup.
        readonly property bool ownsPopup: !!item && (!motion.standalone || !!motion.preferences?.enabled)
            && window instanceof PlasmaCore.AppletPopup
            && (window.appletInterface === item || (window.objectName === "popupWindow"
                && !!item.compactRepresentationItem && window.visualParent === item.compactRepresentationItem))
        readonly property string name: modelData?.title || modelData?.pluginName || ""
        // Removing the native slide hint also removes its moving crop. Both
        // bindings restore the previous values when the popup leaves the panel.
        property Binding slide: Binding {
            target: entry.ownsPopup ? entry.window : null
            property: "animated"
            when: entry.ownsPopup && !!entry.name
            value: false
        }
        property Binding caption: Binding {
            target: entry.ownsPopup ? entry.window : null
            property: "title"
            when: entry.ownsPopup && !!entry.name
            value: entry.name + " · Saiko T1"
        }
    }
}
