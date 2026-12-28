pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.components as PC
import org.kde.ksvg as KSvg

Window {
    id: root
    width: 608
    height: 308
    visible: true

    Repeater {
        model: ["#000000", "#ffffff"]
        Rectangle {
            required property int index
            required property string modelData
            color: modelData
            width: root.width/2
            x: index * width
            height: root.height
            KSvg.FrameSvgItem {
                anchors.fill: parent
                imagePath: "dialogs/background"
            }
            PC.Switch { x: 28; y: 28 }
            PC.Switch { x: 86; y: 28; checked: true }
            PC.CheckBox { x: 150; y: 30 }
            PC.CheckBox { x: 180; y: 30; checked: true }
            PC.RadioButton { x: 220; y: 30 }
            PC.RadioButton { x: 250; y: 30; checked: true }
            PC.Slider { x: 30; y: 72; width: 182; value: .5 }
            PC.RangeSlider { x: 30; y: 112; width: 182; first.value: .23; second.value: .77 }
            PC.Slider { x: 242; y: 65; height: 100; orientation: Qt.Vertical; value: .53 }
            PC.ScrollBar { x: 24; y: 155; width: 188; orientation: Qt.Horizontal; size: .44; position: .27; policy: PC.ScrollBar.AlwaysOn }
            PC.BusyIndicator { x: 30; y: 194; width: 32; height: 32; running: true }
            PC.ComboBox { x: 78; y: 192; width: 128; model: ["Тема"] }
            PC.RoundButton { x: 236; y: 192; width: 36; height: 36; icon.name: "list-add" }
            PC.Button { x: 28; y: 244; width: 100; text: "Готово" }
            PC.TextField { x: 146; y: 244; width: 128; text: "Пример" }
        }
    }
    Timer {
        interval: 380
        running: true
        onTriggered: root.contentItem.grabToImage(result => Qt.exit(result.saveToFile("indicators.png") ? 0 : 1))
    }
}
