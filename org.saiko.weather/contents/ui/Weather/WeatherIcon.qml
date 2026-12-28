pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as K

Item {
    id: glyphItem
    property int extent: 18
    required property string glyph
    implicitWidth: extent
    implicitHeight: extent
    readonly property string variant: K.Theme.textColor.hslLightness > .5 ? "Dark" : "Light"
    Image {
        id: image
        anchors.fill: parent
        sourceSize: Qt.size(96,96)
        fillMode: Image.PreserveAspectFit
        source: glyphItem.glyph ? Qt.resolvedUrl("icons/"+glyphItem.variant+"/"+glyphItem.glyph+".svg") : ""
    }
    K.Icon {
        anchors.fill: parent
        visible: image.status === Image.Error
        source: visible ? glyphItem.glyph : ""
        isMask: true
        roundToIconSize: false
    }
}
