pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami

Rectangle {
    required property QQC.AbstractButton control
    property color ink: Kirigami.Theme.textColor
    property real surface: 0
    property bool over: control.hovered
    property bool selected: control.checked
    readonly property bool dark: ink.hslLightness > .5

    // Use the popup palette for each state. Composite it with the resting
    // surface once, so tiles and flat actions get the same hover contrast.
    readonly property real strength: {
        if (!control.enabled) return 0
        if (control.down) return dark ? .21 : .17
        if (selected && over) return dark ? .175 : .145
        if (selected) return dark ? .135 : .11
        if (over) return dark ? .085 : .06
        return 0
    }
    // At full press, white on the lightest Dark popup would lift a text
    // tile from #535353 to #7d7d7d. Keep the state weights and limit the
    // tint under labels. Icon-only switches keep their existing highlight.
    readonly property color wash: !dark ? "#000000" : control.text ? "#b8b8b8" : "#ffffff"
    color: Qt.alpha(wash, surface + (1 - surface) * strength)
    radius: Math.min(10, height / 2)
    border.width: control.visualFocus ? 1 : 0
    border.color: Qt.alpha(ink, .58)
    Behavior on color { ColorAnimation { duration: Kirigami.Units.veryShortDuration } }
}
