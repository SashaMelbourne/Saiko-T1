// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import "ControlMetrics.js" as Metrics
import "SaikoType.js" as T1
import org.kde.kirigami as Kirigami

Item {
    id: plate
    property int plateTop: 0
    property int rowsAboveTray: 0
    property int rowHeight: 44
    property bool autoHide: false
    property real reveal: !autoHide || !!trayPanel?.quiet || (trayPanel?.unread ?? 0) > 0 ? 1 : 0
    Behavior on reveal {
        enabled: (profile.motion ?? 100) > 0 && Kirigami.Units.shortDuration > 0
        NumberAnimation { duration: Math.round(Kirigami.Units.longDuration * 1.35); easing.type: Easing.InOutCubic }
    }
    readonly property real density: Window.window?.devicePixelRatio ?? Screen.devicePixelRatio
    readonly property color ink: T1.panelInk(profile)
    readonly property var content: Metrics.content(width - 8)
    Repeater {
        model: plate.rowsAboveTray
        delegate: Rectangle {
            required property int index
            x: 4 + Math.round(plate.content.inkInset * plate.density) / plate.density
            width: parent.width - 2 * x
            y: plate.plateTop + Math.round((index + 1) * plate.rowHeight * plate.density) / plate.density
            height: 1
            color: plate.ink
            opacity: index === 0 ? .105 * plate.reveal : .105
            transform: Scale { yScale: 1 / plate.density }
        }
    }
}
