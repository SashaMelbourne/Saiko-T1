pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PC3

PC3.ToolButton {
    id: button
    required property string glyph
    required property string hint
    property int glyphSize: 20
    property bool lit: false
    property color tint: palette.link
    implicitWidth: 32
    implicitHeight: 32
    Accessible.name: hint
    PC3.ToolTip { text: button.hint }
    contentItem: Item {
        Kirigami.Icon {
            anchors.centerIn: parent
            width: button.glyphSize
            height: width
            source: button.glyph
            isMask: true
            color: button.lit ? button.tint : Kirigami.Theme.textColor
        }
    }
}
