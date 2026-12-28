pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PC3
import org.kde.plasma.extras as Extras
import org.kde.plasma.workspace.dbus as DBus
import org.kde.kcmutils as KCM
import "Language.js" as Lang

// Stay inside the shell's AppletPopup, including its position, blur, focus,
// pin state, built-in Escape handling and animation. Keep all tray delegates alive.
Item {
    id: host
    property var tray: null
    readonly property var grid: tray?.hiddenLayout ?? null
    readonly property var popup: grid?.Window.window?.mainItem ?? null
    readonly property var trayState: tray?.systemTrayState ?? null
    readonly property var nativeColumn: Array.from(popup?.children ?? [])
        .find(item => item instanceof ColumnLayout) ?? null
    readonly property var nativeHeading: Array.from(popup?.children ?? [])
        .find(item => item instanceof Extras.PlasmoidHeading) ?? null
    readonly property var arrow: Array.from(tray?.visibleLayout?.parent?.children ?? [])
        .find(item => item instanceof PlasmaCore.ToolTipArea) ?? null
    readonly property var stateData: {
        const raw = settings.properties?.State
        try { return JSON.parse(raw?.value ?? raw ?? "{}") } catch (error) { return {} }
    }
    readonly property bool supported: !!nativeColumn && !!nativeHeading && !!arrow
        && tray?.plasmoid?.location === PlasmaCore.Types.TopEdge
        && stateData?.enabled !== false && stateData?.controlCenter === true && serviceWatcher.registered
    // Theme changes and privilege prompts can fail after a successful D-Bus reply.
    readonly property string serviceError: stateData?.error ?? ""
    onServiceErrorChanged: if (takeover && trayState?.expanded && serviceError) error(serviceError)
    readonly property bool showingGrid: !trayState?.activeApplet && !allItems
    readonly property int centerHeight: takeover ? Math.max(104, Math.min(
        Math.ceil(center.item?.implicitHeight ?? 360), (Screen.desktopAvailableHeight || 760) - 78)) : 0
    readonly property bool takeover: supported && showingGrid && center.status === Loader.Ready
    // Display rows can arrive during the first Wayland configure. Plasma may
    // update both layout hints while keeping the popup at its previous height.
    readonly property var popupWindow: popup?.Window.window ?? null
    readonly property int requestedHeight: takeover && trayState?.expanded
        ? centerHeight + (popupWindow?.topPadding ?? 0) + (popupWindow?.bottomPadding ?? 0) : 0
    onRequestedHeightChanged: if (requestedHeight) Qt.callLater(resizePopup)
    function resizePopup() {
        if (requestedHeight && popupWindow instanceof PlasmaCore.AppletPopup && popupWindow.height !== requestedHeight)
            popupWindow.height = requestedHeight
    }
    property bool allItems: false
    property var pending: null
    property string problem: ""
    parent: popup
    anchors.fill: parent
    visible: takeover
    enabled: visible
    z: 2

    DBus.DBusServiceWatcher {
        id: serviceWatcher
        watchedService: "org.saiko.T1"
        onRegisteredChanged: {
            host.problem = ""
            if (registered) settings.updateAll()
        }
    }
    DBus.Properties {
        id: settings
        service: "org.saiko.T1"
        path: "/SaikoT1"
        iface: service
    }
    Timer { id: dismissProblem; interval: 4500; onTriggered: host.problem = "" }
    function error(text) {
        problem = String(text).replace(/^error:?\s*/i, "") || Lang.pick("Команда недоступна", "Command unavailable")
        dismissProblem.restart()
    }
    function command(method, args) {
        if (pending) return
        problem = ""
        pending = DBus.SessionBus.asyncCall({
            service: settings.service, path: settings.path, iface: settings.iface,
            member: method, arguments: args
        })
        function done() {
            const reply = pending
            pending = null
            const message = String(reply?.value?.value ?? reply?.value ?? "")
            if (!reply || reply.isError || /^error/i.test(message)) {
                error(reply?.error?.message || message)
                return
            }
            settings.updateAll()
            if (method === "OpenSettings" && trayState) trayState.expanded = false
        }
        if (pending.isFinished) done()
        else pending.finished.connect(done)
    }
    function nativeApplet(id, fallback) {
        for (const view of [tray?.visibleLayout, grid]) {
            const slot = Array.from(view?.contentItem?.children ?? [])
                .map(child => child?.item).find(item => item?.itemId === id && !!item?.applet)
            if (slot) {
                slot.applet.expanded = true
                return
            }
        }
        if (fallback) {
            KCM.KCMLauncher.openSystemSettings(fallback)
            trayState.expanded = false
        } else error(Lang.pick("Буфер обмена пуст или его виджет отключён", "The clipboard is empty or its widget is disabled"))
    }
    Connections {
        target: host.trayState
        function onExpandedChanged() {
            if (!host.trayState?.expanded) {
                host.allItems = false
                host.problem = ""
                center.item?.reset()
            } else if (host.takeover) Qt.callLater(host.focusCenter)
        }
    }
    function focusCenter() {
        if (takeover && trayState?.expanded) center.item?.focusFirst()
    }
    onTakeoverChanged: if (takeover) Qt.callLater(focusCenter)
    Binding {
        target: host.nativeColumn
        property: "visible"
        value: false
        when: !!host.nativeColumn && host.takeover
        restoreMode: Binding.RestoreBindingOrValue
    }
    Binding {
        target: host.nativeHeading
        property: "visible"
        value: false
        when: !!host.nativeHeading && host.takeover
        restoreMode: Binding.RestoreBindingOrValue
    }
    Binding {
        target: host.arrow
        property: "visible"
        value: true
        when: !!host.arrow && host.supported && center.status === Loader.Ready
        restoreMode: Binding.RestoreBindingOrValue
    }
    Binding {
        target: host.arrow
        property: "subText"
        value: Lang.pick("Центр управления", "Control Center")
        when: !!host.arrow && host.takeover
        restoreMode: Binding.RestoreBindingOrValue
    }
    // An ordinary sibling in the original header provides a path back to the
    // center without reopening the tray. Its space disappears on every other page.
    PC3.ToolButton {
        id: back
        parent: host.supported && host.allItems && !host.trayState?.activeApplet
            ? host.nativeColumn?.children[0] ?? null : null
        visible: !!parent
        icon.name: "configure-toolbars"
        text: Lang.pick("Центр управления", "Control Center")
        display: PC3.AbstractButton.IconOnly
        CenterTip { text: back.text }
        onClicked: host.allItems = false
    }
    Loader {
        id: center
        anchors.fill: parent
        active: host.supported
        sourceComponent: QuickSettings {
            options: host.stateData
            problem: host.problem
            busy: !!host.pending
            opened: host.takeover && !!host.trayState?.expanded
            hasItems: (host.grid?.itemCount ?? 0) > 0
            onRequest: (method, args) => host.command(method, args)
            onAllItems: {
                host.allItems = true
                host.grid?.forceActiveFocus()
            }
            onDetails: (id, fallback) => host.nativeApplet(id, fallback)
        }
    }
}
