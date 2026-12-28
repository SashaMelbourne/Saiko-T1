pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore

// The native item keeps its bounds. Only the paint reaches into the end caps.
Item {
    id: mark
    property bool pressed: false
    property bool outlined: false
    property bool followPanel: true
    property bool centerOnIcon: false
    readonly property color ink: Kirigami.Theme.textColor.hslLightness > 0.5 ? "#ffffff" : "#000000"
    implicitHeight: 26
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutQuad } }

    function topPanel(item: var): var {
        while (item && item.plasmoid?.pluginName !== "org.kde.panel") item = item.parent
        return item?.plasmoid?.location === PlasmaCore.Types.TopEdge &&
            !item.plasmoid.corona?.editMode ? item : null
    }
    readonly property var panel: followPanel ? topPanel(parent) : null
    // Track the position as neighbours appear or disappear (e.g. the player).
    readonly property real panelX: {
        if (!panel) return 0
        let left = x
        for (let it = parent; it && it !== panel; it = it.parent) left += it.x
        return left
    }
    readonly property real rimInset: panel ? Math.max(0, (panel.height - height) / 2) : 0
    readonly property real arc: panel ? Math.min(18, panel.height / 2, panel.width / 2) : 0
    readonly property real trailing: panel ? panel.width - panelX - width : 0
    readonly property bool leftCap: panelX >= 0 && panelX < arc && rimInset < arc
    readonly property bool rightCap: trailing >= 0 && trailing < arc && rimInset < arc
    // The tray positions its slots at the caps, so keep its paint fixed.
    readonly property real leftExtra: !centerOnIcon && leftCap ? panelX - rimInset : 0
    readonly property real rightExtra: !centerOnIcon && rightCap ? trailing - rimInset : 0
    // The paint centre can differ from the native slot centre at either end.
    // Keep this independent of opacity so hovering never moves a glyph.
    readonly property real contentOffset: (rightExtra - leftExtra) / 2

    Rectangle {
        // Both ends share one radius, including the end facing the divider.
        // At the panel edge keep the curve concentric with the glass.
        readonly property real capRadius: mark.leftCap || mark.rightCap
            ? mark.arc - mark.rimInset : height / 2
        x: -mark.leftExtra
        width: Math.max(0, mark.width + mark.leftExtra + mark.rightExtra)
        height: mark.height
        radius: Math.min(capRadius, height / 2, width / 2)
        color: Qt.alpha(mark.ink, mark.pressed ? 0.06 : 0.04)
        border.width: mark.outlined ? 1 : 0
        border.color: Qt.alpha(mark.ink, 0.60)
    }
}
