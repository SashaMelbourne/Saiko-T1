pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PC
import org.kde.ksvg as KSvg
Window {
    id: win
    visible: true; width: 580; height: 276
    Rectangle {anchors.fill: parent; color: "#202020"}
    Grid {
      x: 16; y: 16; columns: 3; spacing: 16
      Repeater {
        model: ["plain","sunken","raised","hover","selected","selected+hover","normal","pressed","focus-background","base","hover","focus"]
        KSvg.FrameSvgItem {
          required property string modelData
          required property int index
          width: 172; height: 40
          imagePath: "widgets/"+["frame","viewitem","button","lineedit"][Math.floor(index/3)]
          prefix: modelData
        }
      }
    }
    PC.CheckBox { x: 16; y: 236; checked: true }
    PC.CheckBox { x: 92; y: 236; checked: false }
    PC.RadioButton { x: 144; y: 236; checked: true }
    PC.RadioButton { x: 204; y: 236; checked: false }
    Timer {interval:330;running:true;onTriggered:win.contentItem.grabToImage(img=>{img.saveToFile("radii.png");Qt.quit()})}
}
