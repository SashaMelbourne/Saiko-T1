// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtCore
import org.kde.kirigami as Kirigami
import org.kde.plasma.workspace.osd

// Native Plasma owns the window, display, duration, event routing and blur.
// When Saiko T1 is off, use the installed Plasma OsdItem without restyling it.
OsdWindow {
    id: root
    property int timeout: 1800
    property var osdValue
    property int osdMaxValue: 100
    property string osdAdditionalText: ""
    property string icon
    property bool showingProgress: false
    property bool saikot1: false
    readonly property real available: Math.max(100, Screen.desktopAvailableWidth / 2)
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    width: Math.min(available, Math.max(saikot1 ? 112 : Kirigami.Units.gridUnit * 15,
                                       mainItem.implicitWidth)) + leftPadding + rightPadding
    height: mainItem.implicitHeight + topPadding + bottomPadding
    Settings {
        id: options
        category: "SaikoT1"
        location: "@SETTINGS@"
    }
    function refresh() {
        options.sync()
        saikot1 = String(options.value("Enabled", false)) === "true"
    }
    Component.onCompleted: refresh()
    onVisibleChanged: {
        if (visible) refresh()
    }
    mainItem: Loader {
        id: body
        source: root.saikot1 ? Qt.resolvedUrl("Capsule.qml") : "@NATIVE@"
        onLoaded: {
            item.osdValue = Qt.binding(() => root.osdValue)
            item.osdMaxValue = Qt.binding(() => root.osdMaxValue)
            item.osdAdditionalText = Qt.binding(() => root.osdAdditionalText)
            item.icon = Qt.binding(() => root.icon)
            item.showingProgress = Qt.binding(() => root.showingProgress)
        }
    }
}
