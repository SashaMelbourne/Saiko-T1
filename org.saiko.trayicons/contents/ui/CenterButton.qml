pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PC3

QQC.AbstractButton {
    id: button
    property string glyph
    property string hint: ""
    property bool selected: false
    property bool stacked: false
    property bool leading: false
    property int glyphSize: 17
    property real surface: 0
    property int weight: Font.Medium
    property color ink: Kirigami.Theme.textColor
    property color glyphColor: ink
    implicitHeight: stacked ? 54 : 32
    implicitWidth: text ? Math.max(implicitHeight, contentItem.implicitWidth + 18) : implicitHeight
    hoverEnabled: true
    activeFocusOnTab: true
    Accessible.name: hint || text
    Accessible.role: Accessible.Button
    CenterTip { text: button.hint || (caption.truncated ? button.text : "") }
    opacity: enabled ? 1 : .48
    padding: 0
    background: CenterHighlight {
        control: button
        ink: button.ink
        selected: button.selected
        surface: button.surface
    }
    contentItem: Item {
        implicitWidth: inner.implicitWidth
        GridLayout {
            id: inner
            anchors.centerIn: parent
            width: button.leading || button.stacked ? parent.width
                : Math.max(0, Math.min(implicitWidth, parent.width - 6))
            height: parent.height
            columns: button.stacked ? 1 : 2
            columnSpacing: 7
            rowSpacing: 3
            uniformCellWidths: false
            Kirigami.Icon {
                visible: !!button.glyph
                source: button.glyph
                color: button.glyphColor
                isMask: true
                Layout.leftMargin: button.leading && !button.stacked ? 9 : 0
                Layout.alignment: Qt.AlignHCenter | (button.stacked ? Qt.AlignBottom : Qt.AlignVCenter)
                Layout.preferredHeight: button.glyphSize
                Layout.preferredWidth: button.glyphSize
            }
            PC3.Label {
                id: caption
                visible: !!button.text
                text: button.text
                font.weight: button.weight
                font.pointSize: Math.max(9, Kirigami.Theme.defaultFont.pointSize - (button.stacked ? 1 : 0))
                color: button.ink
                textFormat: Text.PlainText
                elide: Text.ElideRight
                horizontalAlignment: button.leading ? Text.AlignLeft : Text.AlignHCenter
                Layout.minimumWidth: 0
                Layout.fillWidth: button.leading
                Layout.rightMargin: button.leading ? 9 : 0
                Layout.alignment: Qt.AlignHCenter | (button.stacked ? Qt.AlignTop : Qt.AlignVCenter)
            }
        }
    }
}
