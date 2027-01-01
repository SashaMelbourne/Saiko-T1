// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

Controls.Menu {
    id: panelMenu
    property var fortnite: null
    readonly property bool russian: Qt.locale().name.startsWith("ru")
    readonly property bool pinned: lab?.readingsVisible ?? false
    // A cold subscription can miss the first two seconds of an open menu.
    // Keep one pair warm for the lifetime of the visible left launcher.
    readonly property Thermals probes: Thermals {
        active: panelMenu.visible || panelMenu.pinned || !!panelMenu.parent?.Window.window?.visible
        monitorMemory: !panelMenu.fortnite?.shown && panelMenu.pinned && !(lab?.loadGraphs && statusPanel?.monitorAvailable)
    }

    popupType: Controls.Popup.Window
    Controls.MenuItem {
        id: temperatures
        objectName: "temperatureAction"
        readonly property string hint: panelMenu.pinned
            ? (panelMenu.russian ? "Скрыть виджет" : "Hide widget")
            : (panelMenu.russian ? "Показать над лотком" : "Show above system tray")
        text: "CPU " + panelMenu.probes.cpuText + "    GPU " + panelMenu.probes.gpuText
        Accessible.name: text
        Accessible.description: hint
        icon.name: panelMenu.pinned ? "window-unpin-symbolic" : "window-pin-symbolic"
        onTriggered: lab.sensors()

        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing
            Kirigami.Icon {
                Layout.leftMargin: Kirigami.Units.smallSpacing * 2
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Layout.preferredWidth
                source: temperatures.icon.name
                isMask: true
                color: values.color
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.rightMargin: Kirigami.Units.smallSpacing
                spacing: 1
                Controls.Label {
                    id: values
                    text: temperatures.text
                    color: temperatures.down ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                    font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
                    font.weight: T1.action.weight
                    font.features: ({ "tnum": 1 })
                }
                Controls.Label {
                    text: temperatures.hint
                    font: Kirigami.Theme.smallFont
                    color: values.color
                    opacity: .8
                }
            }
        }
    }
    Controls.MenuItem {
        text: panelMenu.russian ? "Уведомления" : "Notifications"
        icon.name: "notification-inactive-symbolic"
        checkable: true
        enabled: !!trayPanel?.noticesAvailable
        checked: !!lab?.noticesVisible
        onTriggered: lab.noticesVisible = checked
    }
    Controls.MenuItem {
        text: panelMenu.russian ? "Настройки панелей" : "Panel settings"
        icon.name: "configure"
        onTriggered: lab.settings()
    }
    Controls.MenuItem {
        id: showPanel
        objectName: "fortniteAction"
        text: panelMenu.fortnite?.actionText ?? "Fortnite"
        enabled: !!panelMenu.fortnite?.fits && !!panelMenu.fortnite?.optedIn
        Accessible.description: panelMenu.fortnite?.profileText ?? ""
        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing
            GameGlyph { glyph: "fortnite"; size: 20; ink: showPanel.palette.buttonText }
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                FortniteText {
                    text: showPanel.text
                    compact: true; primary: true
                    color: showPanel.highlighted ? showPanel.palette.highlightedText : showPanel.palette.buttonText
                }
                FortniteText {
                    text: showPanel.Accessible.description
                    compact: true; opacity: .8
                    color: showPanel.highlighted ? showPanel.palette.highlightedText : showPanel.palette.buttonText
                }
            }
        }
        onTriggered: panelMenu.fortnite.togglePanel()
    }
    Controls.MenuItem {
        objectName: "fortniteHistoryAction"
        text: panelMenu.fortnite?.historyActionText ?? "Fortnite · Last session"
        enabled: !!panelMenu.fortnite?.historyCanToggle
        onTriggered: panelMenu.fortnite.toggleHistory()
    }
    Controls.Menu {
        title: panelMenu.russian ? "Таймер" : "Timer"
        enabled: typeof fileShelf !== "undefined" && !!fileShelf
        icon.name: "chronometer"
        component Preset: Controls.MenuItem {
            required property int minutes
            text: minutes + (panelMenu.russian ? " мин" : " min")
            onTriggered: fileShelf.timerRequested(minutes * 60)
        }
        Preset { minutes: 1 }
        Preset { minutes: 5 }
        Preset { minutes: 15 }
        Preset { minutes: 25 }
    }
}
