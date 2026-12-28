pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.extras as PlasmaExtras

// Plasma's popup owns the only background, blur, border, shadow and outer padding.
PlasmaExtras.Representation {
    required property int panelWidth
    required property int panelHeight
    readonly property color accent: palette.link
    readonly property color ink: Kirigami.Theme.textColor
    readonly property color sub: Qt.alpha(ink, 0.72)
    implicitWidth: panelWidth
    implicitHeight: panelHeight
    Layout.minimumWidth: panelWidth
    Layout.minimumHeight: panelHeight
    Layout.preferredWidth: panelWidth
    Layout.preferredHeight: panelHeight
    Layout.maximumHeight: panelHeight
    Layout.maximumWidth: panelWidth
    background: null
}
