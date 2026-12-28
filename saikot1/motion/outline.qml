// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Window
import org.kde.kirigami as Kirigami

// KWin supplies the union of the dragged window and the prospective tile.
// Only the preview moves. The compositor still owns snapping and input.
Window {
    id: preview
    flags: Qt.BypassWindowManagerHint | Qt.FramelessWindowHint | Qt.WindowTransparentForInput
    color: "transparent"
    x: outline.unifiedGeometry.x
    y: outline.unifiedGeometry.y
    width: outline.unifiedGeometry.width
    height: outline.unifiedGeometry.height
    visible: outline.active

    readonly property int animationDuration: Math.round(Kirigami.Units.longDuration * .8)
    property rect origin
    property real progress: 1

    onVisibleChanged: {
        reveal.stop()
        progress = 1
        // Kirigami can return a 1 ms minimum when desktop motion is off.
        // Don't show the start rectangle for a whole frame in that case.
        if (!visible || animationDuration <= 1) return
        const from = outline.visualParentGeometry
        if (from.width <= 0 || from.height <= 0) return
        origin = Qt.rect(from.x, from.y, from.width, from.height)
        reveal.start()
    }

    NumberAnimation {
        id: reveal
        target: preview
        property: "progress"
        from: 0
        to: 1
        duration: preview.animationDuration
        easing.type: Easing.OutCubic
    }

    Rectangle {
        readonly property bool light: Kirigami.Theme.textColor.hslLightness < .5
        readonly property real inset: Math.min(5, outline.geometry.width / 4, outline.geometry.height / 4)
        function mix(a: real, b: real): real { return a + (b - a) * preview.progress }
        x: mix(preview.origin.x, outline.geometry.x) - outline.unifiedGeometry.x + inset
        y: mix(preview.origin.y, outline.geometry.y) - outline.unifiedGeometry.y + inset
        width: Math.max(0, mix(preview.origin.width, outline.geometry.width) - 2 * inset)
        height: Math.max(0, mix(preview.origin.height, outline.geometry.height) - 2 * inset)
        radius: 12
        // Both roles are sampled from the wallpaper. The link keeps the
        // hue visible even if the selection colour is a neutral fallback.
        readonly property color pigment: Qt.tint(Kirigami.Theme.highlightColor,
                                                 Qt.alpha(Kirigami.Theme.linkColor, .73))
        color: Qt.alpha(pigment, light ? .13 : .16)
        border.color: Qt.alpha(Kirigami.Theme.linkColor, light ? .48 : .56)
        border.width: 1
        opacity: .35 + .65 * preview.progress
    }
}
