pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: meter
    required property real fraction
    property color tint: palette.link
    implicitHeight: 5
    radius: height / 2
    color: Qt.alpha(palette.windowText, 0.12)
    Rectangle {
        height: parent.height
        radius: parent.radius
        width: parent.width * Math.min(1, Math.max(0, meter.fraction))
        color: meter.tint
        Behavior on width { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
    }
}
