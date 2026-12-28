pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as K
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.extras as PlasmaExtras
import org.kde.plasma.clock
import org.kde.plasma.workspace.calendar as PC
import "Calendar"

PlasmoidItem {
    id: root
    PanelPopupMotion { standalone: root }
    readonly property bool panel: [PlasmaCore.Types.Horizontal, PlasmaCore.Types.Vertical].includes(Plasmoid.formFactor)
    preferredRepresentation: panel ? compactRepresentation : fullRepresentation
    readonly property var ru: Qt.locale("ru_RU")
    Clock { id: clock }
    toolTipMainText: clock.dateTime.toLocaleDateString(ru, Locale.LongFormat)
    compactRepresentation: QQC.AbstractButton {
        id: compact
        implicitWidth: 32
        implicitHeight: 32
        Accessible.name: root.toolTipMainText
        onClicked: root.expanded = !root.expanded
        hoverEnabled: true
        background: Rectangle {
            radius: Math.min(height/2, 12)
            color: Qt.alpha(K.Theme.textColor, root.expanded || compact.down ? .06 : compact.hovered ? .04 : 0)
        }
        contentItem: Text {
            text: clock.dateTime.toLocaleDateString(root.ru, "dd")
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: K.Theme.textColor
            font.features: ({ "tnum": 1 })
            font.weight: Font.DemiBold
        }
    }
    fullRepresentation: PlasmaExtras.Representation {
        implicitWidth: pane.implicitWidth
        implicitHeight: pane.implicitHeight
        Layout.preferredWidth: implicitWidth
        Layout.preferredHeight: implicitHeight
        Layout.minimumWidth: Math.round(350 * pane.scaleUnit)
        Layout.minimumHeight: Math.round(310 * pane.scaleUnit)
        background: null
        PC.Calendar {
            id: dates
            days: 7
            weeks: 6
            firstDayOfWeek: Qt.locale().firstDayOfWeek
            today: clock.dateTime
        }
        CalendarPane {
            id: pane
            anchors.fill: parent
            backend: dates
            accent: root.palette.link
            focus: true
        }
        Connections {
            target: root
            function onExpandedChanged(): void { if (root.expanded) pane.reset() }
        }
    }
}
