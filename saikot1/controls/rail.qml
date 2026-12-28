pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.ksvg as KSvg
Window {
    id: win
    visible: true
    width: 496
    height: 184
    Rectangle {anchors.fill: parent; color:"#777777"}
    Repeater {
        model: ["north", "south", "west", "east"]
        KSvg.FrameSvgItem {
            id: rail
            required property string modelData
            required property int index
            readonly property bool vertical: index >= 2
            x: vertical ? 360 + (index-2)*68 : 12
            y: vertical ? 12 : 14 + index*84
            width: vertical ? 50 : 320
            height: vertical ? 160 : 50
            imagePath: "widgets/containment-controls"
            prefix: modelData
            KSvg.SvgItem {
                anchors.centerIn: parent
                imagePath: rail.imagePath
                elementId: rail.vertical ? "vertical-centerindicator" : "horizontal-centerindicator"
                width: rail.vertical ? rail.width : naturalSize.width
                height: rail.vertical ? naturalSize.height : rail.height
            }
            Repeater {
                model: ["minslider", "offsetslider", "maxslider"]
                KSvg.SvgItem {
                    required property int index
                    required property string modelData
                    imagePath: rail.imagePath
                    elementId: rail.modelData + "-" + modelData
                    width: naturalSize.width
                    height: naturalSize.height
                    x: Math.round(rail.width * (rail.vertical ? .5 : .25*(index+1)) - width/2)
                    y: Math.round(rail.height * (rail.vertical ? .25*(index+1) : .5) - height/2)
                }
            }
        }
    }
    Timer {interval:300;running:true; onTriggered:win.contentItem.grabToImage(img=>{img.saveToFile("rail.png"); Qt.quit()})}
}
