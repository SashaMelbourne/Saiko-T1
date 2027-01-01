// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtCore
import "SaikoType.js" as T1
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

Item {
    id: panel
    property var fortnite: null

    readonly property bool russian: Qt.locale().name.split("_")[0] === "ru"
    readonly property color ink: T1.panelInk(profile)
    readonly property bool animate: (profile.motion ?? 100) > 0 && Kirigami.Units.shortDuration > 0
    readonly property real edgeWidth: width/2
    readonly property real inset: Math.min(27, Math.max(19, width * .13))
    // Saiko publishes the full accent in Colors:Tooltip/DecorationFocus.
    // The Plasma Kirigami style can return black for that role. Read only
    // this existing key, with no bound Settings properties to write back.
    Settings {
        id: scheme
        location: StandardPaths.locate(StandardPaths.GenericConfigLocation, "kdeglobals")
        category: "Colors:Tooltip"
    }
    property color markInk: palette.link
    // Use the published hue. Only the opted-in, dark-backed rail needs
    // accent.py's bright action tone (V .94, minimum relative luminance .36).
    // Keep markInk unchanged for the separate application catalogue.
    readonly property bool brightPanel: profile.theme === "light" && profile.leftBrightText === true
    readonly property color actionInk: brightPanel ? brightAction(markInk) : markInk
    // Light's compositor remaps bright neutral strokes in the launcher row.
    // In the manual high-contrast mode both launch actions use the same role.
    readonly property color controlInk: brightPanel ? actionInk : ink
    function linear(c: real): real {
        return c <= .04045 ? c / 12.92 : Math.pow((c + .055) / 1.055, 2.4)
    }
    function luminance(c: color): real {
        return .2126 * linear(c.r) + .7152 * linear(c.g) + .0722 * linear(c.b)
    }
    function brightAction(c: color): color {
        // Below the compositor's chroma cutoff even an almost-white accent
        // is inverted. A neutral midtone stays legible through either pass.
        if (c.hsvSaturation < .14) return Qt.tint(T1.lightInk, Qt.alpha(T1.darkInk, .5))
        if (luminance(c) >= .36) return c
        const hue = Math.max(0, c.hsvHue)
        const sat = c.hsvSaturation
        const tone = Qt.hsva(hue, sat, .94, 1)
        if (luminance(tone) >= .36) return tone
        const desaturate = luminance(Qt.hsva(hue, sat, 1, 1)) < .36
        let lo = 0, hi = 1
        for (let i = 0; i < 12; ++i) {
            const t = (lo + hi) / 2
            const test = desaturate ? Qt.hsva(hue, sat * (1 - t), 1, 1)
                                    : Qt.hsva(hue, sat, .94 + .06 * t, 1)
            if (luminance(test) >= .36) hi = t
            else lo = t
        }
        return desaturate ? Qt.hsva(hue, sat * (1 - hi), 1, 1)
                          : Qt.hsva(hue, sat, .94 + .06 * hi, 1)
    }
    function updateMark(): void {
        scheme.sync()
        const rgb = String(scheme.value("DecorationFocus", "")).split(",").map(Number)
        markInk = rgb.length === 3 && rgb.every(v => Number.isInteger(v) && v >= 0 && v <= 255)
                ? Qt.rgba(rgb[0]/255, rgb[1]/255, rgb[2]/255, 1) : palette.link
    }
    Component.onCompleted: updateMark()
    SystemPalette { onPaletteChanged: Qt.callLater(panel.updateMark) }
    readonly property string menuHint: russian ? "Правая кнопка — виджеты и настройки панелей"
                                              : "Right-click for widgets and panel settings"

    Item {
        id: menuAnchor
        parent: applications.parent ?? panel
        x: panel.width + 16
        width: 1
        height: 1
    }
    PanelMenu { id: menu; parent: menuAnchor; fortnite: panel.fortnite }
    function showMenu(): void {
        // The popup has no polished content height on its first opening.
        let total = menu.topPadding + menu.bottomPadding + menu.spacing * (menu.count - 1)
        for (let i = 0; i < menu.count; ++i) total += menu.itemAt(i).implicitHeight
        menu.height = total
        menuAnchor.y = Math.round((panel.height - total) / 2) - 1
        menu.popup(menuAnchor, 0, 0)
    }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Menu) {
            event.accepted = true
            if (!event.isAutoRepeat) panel.showMenu()
        }
    }

    component Button: T.AbstractButton {
        id: button
        height: panel.height
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.description: panel.menuHint
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: panel.showMenu()
        }
        required property bool primary
        width: panel.edgeWidth
        contentItem: Item {
            Item {
                id: image
                readonly property real center: button.primary ? panel.inset : parent.width - panel.inset
                x: center - width / 2
                anchors.verticalCenter: parent.verticalCenter
                width: button.primary ? 22 : 26
                height: width
                scale: !panel.animate ? 1 : button.down ? .88 : button.hovered ? 1.12 : 1
                opacity: button.down ? .68 : button.visualFocus || button.hovered ? 1 : .9
                SaikoMark {
                    visible: button.primary
                    anchors.fill: parent
                    ink: panel.actionInk
                }
                Kirigami.Icon {
                    visible: !button.primary
                    anchors.centerIn: parent
                    width: image.width * 2
                    height: width
                    scale: .5
                    source: button.primary ? "" : "search"
                    isMask: true
                    color: panel.controlInk
                    roundToIconSize: false
                    animated: false
                    smooth: true
                }
                Behavior on scale {
                    enabled: panel.animate
                    NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
                }
                Behavior on opacity {
                    enabled: panel.animate
                    NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
                }
            }
            Rectangle {
                visible: button.visualFocus
                x: image.center - width / 2
                y: parent.height - 2
                width: 14
                height: 2
                radius: 1
                color: panel.controlInk
            }
        }
    }

    Button {
        id: applications
        objectName: "applicationsButton"
        Accessible.name: panel.russian ? "Приложения" : "Applications"
        primary: true
        onClicked: lab.applications(panel)
    }
    Button {
        objectName: "searchButton"
        anchors.right: parent.right
        Accessible.name: panel.russian ? "Найти приложение" : "Find an application"
        primary: false
        onClicked: lab.search()
    }
}
