pragma ComponentBehavior: Bound
import QtQuick
import org.kde.ksvg as KSvg

Window {
    id: root
    width: 652
    height: 202
    visible: true
    color: "#171717"
    Rectangle { anchors.fill: parent; color: "#171717" }
    Row {
        x: 20
        y: 16
        spacing: 12
        Repeater {
            model: ["Обычно", "Наведение", "Нажатие", "Фокус"]
            Column {
                id: col
                required property int index
                required property string modelData
                spacing: 12
                Text {
                    color: "#b5b5b5"
                    font.pixelSize: 13
                    font.family: "Inter"
                    height: 20
                    text: col.modelData
                }
                Repeater {
                    model: ["normal", "toolbutton", "base"]
                    Item {
                        id: cell
                        required property int index
                        required property string modelData
                        width: 144
                        height: 36
                        readonly property string file: index === 2 ? "lineedit" : "button"
                        KSvg.FrameSvgItem {
                            id: base
                            anchors.fill: parent
                            imagePath: Qt.resolvedUrl("widgets/" + cell.file + ".svgz").toString()
                            prefix: cell.modelData
                            visible: cell.index !== 1
                        }
                        KSvg.FrameSvgItem {
                            anchors.fill: parent
                            imagePath: base.imagePath
                            prefix: (cell.index === 1 ? "toolbutton-" : "") + (cell.index === 2
                                ? ["base", "hover", "focus", "focusframe"][col.index]
                                : ["normal", "hover", "pressed", "focus"][col.index])
                            visible: col.index !== 0
                        }
                        Text {
                            anchors.centerIn: parent
                            color: cell.index === 2 ? "#ababab" : "#f3f3f3"
                            text: ["Применить", "Отмена", "Поиск…"][cell.index]
                            font.pixelSize: 14
                            font.family: "Inter"
                        }
                    }
                }
            }
        }
    }
    Timer {
        interval: 450
        running: true
        onTriggered: root.contentItem.grabToImage(img => {
            img.saveToFile("preview.png")
            Qt.quit()
        })
    }
}
