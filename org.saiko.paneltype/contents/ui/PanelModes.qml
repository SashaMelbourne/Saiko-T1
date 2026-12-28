pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.workspace.dbus as DBus
import "Language.js" as Lang

PlasmaCore.ToolTipArea {
    id: modes
    required property var settings
    required property color accent
    required property string panelId
    required property bool trayOpen
    signal dismissTray()
    readonly property string service: "org.saiko.T1"
    readonly property var options: settings.modeOptions ?? []
    readonly property int current: Math.max(0, options.findIndex(option => option[0] === settings.mode))
    readonly property bool busy: !!settings.gameRequest || !!pending
    property var pending: null
    property string failure: ""
    // Older services send only a localized error message.
    readonly property bool modeError: settings.errorKey === "game" ||
        (settings.errorKey === undefined && /режим|mode/i.test(settings.error ?? ""))
    property string registeredPanel: ""
    readonly property color ink: Kirigami.Theme.textColor
    readonly property alias menu: popup
    location: PlasmaCore.Types.TopEdge
    active: !popup.visible
    mainText: busy ? Lang.pick("Переключение режима…", "Switching mode…") : Lang.pick("Режимы · ", "Modes · ") + (options[current]?.[1] ?? "")
    subText: failure || (options[current]?.[2] ?? "")
    mainItem: CompactTip { heading: modes.mainText; detail: modes.subText }

    function call(method: string, args: var): var {
        return DBus.SessionBus.asyncCall({service: service, path: "/SaikoT1",
            iface: service, member: method, arguments: args})
    }
    // The host exists only on a dedicated top tray in an active Saiko T1 theme.
    Component.onCompleted: {
        registeredPanel = panelId
        if (registeredPanel) call("ModeTray", [registeredPanel, true])
    }
    Component.onDestruction: if (registeredPanel) call("ModeTray", [registeredPanel, false])

    function choose(index: int): void {
        if (busy) return
        const option = options[index]
        if (option && option[0] === settings.mode) {
            popup.hide()
            return
        }
        failure = ""
        pending = option ? call("Mode", [option[0]]) : call("OpenModes", [])
        function finished() {
            const reply = pending
            pending = null
            const value = String(reply.value?.value ?? reply.value ?? "")
            if (reply.isError) failure = Lang.pick("Служба Saiko T1 недоступна", "Saiko T1 service unavailable")
            else if (value.startsWith("error:")) failure = value.slice(6).trim()
            else popup.hide()
        }
        if (pending.isFinished) finished()
        else pending.finished.connect(finished)
    }

    QQC2.AbstractButton {
        id: button
        anchors.fill: parent
        Accessible.name: modes.mainText
        hoverEnabled: true
        padding: 0
        background: Item {
            PanelHighlight {
                anchors.centerIn: parent
                width: 28
                centerOnIcon: true
                pressed: button.down
                outlined: button.visualFocus
                opacity: button.hovered || button.down || button.visualFocus || popup.visible ? 1 : 0
            }
        }
        contentItem: Item {
            Kirigami.Icon {
                anchors.centerIn: parent
                width: Math.min(22, button.width)
                height: width
                source: modes.options[modes.current]?.[3] ?? "sliders-symbolic"
                isMask: true
                color: modes.settings.mode === "normal" ? modes.ink : modes.accent
                opacity: modes.busy ? 0.6 : 1
            }
        }
        onClicked: {
            if (popup.visible) {
                popup.hide()
                return
            }
            modes.hideImmediately()
            modes.failure = ""
            popup.show()
            popup.requestActivate()
            rows.itemAt(modes.current)?.forceActiveFocus(Qt.PopupFocusReason)
        }
    }

    // Anchor to the whole panel. The Saiko T1 KWin effect owns the reveal
    // for tagged applet popups, just like the adjacent tray.
    PlasmaCore.AppletPopup {
        id: popup
        title: Lang.pick("Режимы · Saiko T1", "Modes · Saiko T1")
        visualParent: button
        popupDirection: Qt.BottomEdge
        floating: false
        margin: Kirigami.Units.largeSpacing
        animated: false
        hideOnWindowDeactivate: true
        // Let focus transfer first. Hiding the active popup synchronously
        // can send a late deactivate to its replacement on Wayland.
        // A pinned tray may still be open once we have focus.
        onActiveChanged: if (active && visible && modes.trayOpen) modes.dismissTray()
        visible: false
        mainItem: Column {
            id: list
            Layout.minimumWidth: Math.ceil(Math.max(236, measure.implicitWidth + 80))
            Layout.maximumWidth: Layout.minimumWidth
            Layout.minimumHeight: implicitHeight
            Layout.maximumHeight: implicitHeight
            spacing: 2
            Keys.onEscapePressed: popup.hide()
            Keys.onUpPressed: event => navigate(-1)
            Keys.onDownPressed: event => navigate(1)
            function navigate(step: int): void {
                const count = rows.count
                for (let i = 0; i < count; ++i) {
                    if (rows.itemAt(i)?.activeFocus) {
                        rows.itemAt((i + step + count) % count).forceActiveFocus(Qt.TabFocusReason)
                        return
                    }
                }
            }
            Text {
                id: measure
                visible: false
                text: Lang.pick("Настроить режимы…", "Configure modes…")
                font: Kirigami.Theme.defaultFont
            }
            QQC2.Label {
                leftPadding: 12
                topPadding: 6
                bottomPadding: 6
                text: Lang.pick("Режимы", "Modes")
                font.weight: Font.DemiBold
                color: modes.ink
                opacity: .76
            }
            Repeater {
                id: rows
                model: modes.options.length + 1
                delegate: QQC2.AbstractButton {
                    id: row
                    required property int index
                    readonly property var option: modes.options[index]
                    readonly property bool selected: !!option && option[0] === modes.settings.mode
                    width: list.width
                    height: Math.max(36, label.implicitHeight + 14)
                    hoverEnabled: true
                    padding: 0
                    enabled: !modes.busy
                    text: option?.[1] ?? Lang.pick("Настроить режимы…", "Configure modes…")
                    Accessible.name: text
                    Accessible.role: option ? Accessible.RadioButton : Accessible.Button
                    Accessible.checked: selected
                    Accessible.description: option?.[2] ?? ""
                    onClicked: modes.choose(index)
                    background: Rectangle {
                        radius: 10
                        color: Qt.alpha(modes.ink, row.down ? .06 : row.hovered || row.visualFocus ? .05
                            : row.selected ? .04 : 0)
                        Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration } }
                    }
                    contentItem: Item {
                        opacity: row.enabled ? 1 : .65
                        Kirigami.Icon {
                            width: 18
                            height: width
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            isMask: true
                            color: row.selected ? modes.accent : modes.ink
                            source: row.option?.[3] ?? "settings-configure-symbolic"
                        }
                        QQC2.Label {
                            id: label
                            anchors.left: parent.left
                            anchors.leftMargin: 41
                            anchors.right: parent.right
                            anchors.rightMargin: row.option ? 36 : 10
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.text
                            elide: Text.ElideRight
                            color: modes.ink
                        }
                        Kirigami.Icon {
                            anchors.right: parent.right
                            anchors.rightMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            width: 16
                            height: width
                            visible: row.selected
                            source: "checkmark-symbolic"
                            isMask: true
                            color: modes.accent
                        }
                    }
                }
            }
            QQC2.Label {
                width: list.width
                padding: 10
                visible: !!text
                text: modes.failure || (modes.modeError ? (modes.settings.error ?? "") : "")
                wrapMode: Text.Wrap
                color: Kirigami.Theme.negativeTextColor
            }
        }
    }
}
