pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.workspace.dbus as DBus
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import "SaikoT1" as P
import "SaikoT1/Language.js" as Lang

PlasmoidItem {
    id: root
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation
    // Keep the existing session and its power-management cookies alive.
    // Only the visual slot moves to the tray. Standalone installs keep it.
    property bool trayReady: false
    readonly property bool inTray: trayReady && !Plasmoid.containment?.corona?.editMode
    Plasmoid.status: inTray ? PlasmaCore.Types.HiddenStatus : PlasmaCore.Types.ActiveStatus
    Layout.minimumWidth: inTray ? 0 : 32
    Layout.maximumWidth: inTray ? 0 : 32
    Layout.preferredWidth: inTray ? 0 : 32
    Layout.fillHeight: !inTray
    Layout.maximumHeight: inTray ? 0 : Infinity
    toolTipItem: P.CompactTip {
        heading: root.toolTipMainText
        detail: root.toolTipSubText
    }
    toolTipMainText: session.busy ? Lang.pick("Переключение…", "Switching…") :
        session.active ? Lang.pick("Игровой режим включён", "Game Mode is on") : Lang.pick("Игровой режим", "Game Mode")
    toolTipSubText: session.problem || (session.active ?
        (session.gpuStatus ? session.gpuStatus + "\n" : "") + Lang.pick("Нажми, чтобы вернуть настройки", "Click to restore your settings") :
        Lang.pick("Производительный профиль, без всплывающих уведомлений и автоматического сна", "Performance profile with notifications and automatic sleep disabled"))
    GameSession {
        id: session
        settings: root.Plasmoid.configuration
    }
    // Only react to a new explicit request, never to the initial snapshot.
    // Reconnecting after a shell restart must not reopen an authorization prompt.
    DBus.DBusServiceWatcher {
        id: controller
        busType: DBus.BusType.Session
        watchedService: "org.saiko.T1"
        onRegisteredChanged: {
            if (registered) Qt.callLater(state.updateAll)
            else root.trayReady = false
        }
    }
    DBus.Properties {
        id: state
        property string handled: ""
        busType: DBus.BusType.Session
        service: controller.registered ? controller.watchedService : ""
        path: "/SaikoT1"
        iface: service
        function snapshot(raw: var): var {
            try {
                const v = JSON.parse(String(raw?.value ?? raw))
                root.trayReady = !!v.enabled && !!v.modeTray
                return v
            } catch (_) { return null }
        }
        onRefreshed: snapshot(properties?.State)
        onPropertiesChanged: (owner,changed) => {
            if (owner!==service || changed.State===undefined) return
            const v = snapshot(changed.State)
            if (!v?.gameRequest || handled===v.gameRequest) return
            if (!v.enabled && !v.gameRequest.startsWith("off-")) return
            handled=v.gameRequest
            if (session.busy || !/^(on|off)-[0-9]+$/.test(handled)) return
            if (handled.startsWith("on-")!==session.active) session.toggle()
        }
    }
    fullRepresentation: Item {
        PlasmaCore.ToolTipArea {
            visible: !root.inTray
            anchors.fill: parent
            mainItem: root.toolTipItem
            mainText: root.toolTipMainText
            subText: root.toolTipSubText
            location: Plasmoid.location
            P.Action {
                id: gameButton
                anchors.centerIn: parent
                width: 30
                height: 28
                // Centre the glyph even when this becomes the last button.
                leftPadding: Math.max(0, surface.rightExtra - surface.leftExtra)
                rightPadding: Math.max(0, surface.leftExtra - surface.rightExtra)
                hoverEnabled: true
                onHoveredChanged: session.showStatus = hovered
                background: Item {
                    P.PanelHighlight {
                        id: surface
                        anchors.centerIn: parent
                        width: 28
                        pressed: gameButton.down
                        outlined: gameButton.visualFocus
                        opacity: gameButton.enabled && (gameButton.hovered || pressed || outlined) ? 1 : 0
                    }
                }
                glyph: "input-gamepad-symbolic"
                glyphSize: 22
                hint: ""
                Accessible.name: root.toolTipMainText
                enabled: !session.busy
                lit: session.active || !!session.problem
                tint: session.problem ? Kirigami.Theme.negativeTextColor : root.palette.link
                onClicked: session.toggle()
            }
        }
    }
}
