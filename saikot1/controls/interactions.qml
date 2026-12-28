pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.components as PC
import org.kde.ksvg as KSvg
import "private" as Private

// Render simultaneous states with Plasma's real composition order and text.
Window {
    id: win
    visible: true
    width: 832; height: 360
    Repeater {
        model: ["#000000", "#ffffff"]
        Rectangle {
            required property string modelData
            required property int index
            x: width * index; width: 416; height: 360
            color: modelData
            KSvg.FrameSvgItem { anchors.fill: parent; imagePath: "dialogs/background" }
            Repeater {
                model: ["Кнопка", "Наведение", "Выбрано", "Фокус", "Фокус и выбор", "Все состояния"]
                Item {
                    id: row
                    required property int index
                    required property string modelData
                    x: 24; y: 24 + index * 52
                    width: 368; height: 40
                    readonly property bool hoverState: index === 1 || index === 5
                    readonly property bool checkedState: index === 2 || index >= 4
                    readonly property bool focusState: index >= 3
                    PC.Button {
                        width: 176; height: 40
                        text: row.modelData
                        font.family: "Inter"; font.pixelSize: 15; font.weight: Font.Medium
                        background: Private.RaisedButtonBackground {
                            hovered: row.hoverState
                            pressed: false
                            checked: row.checkedState
                            focused: row.focusState
                        }
                    }
                    PC.Button {
                        x: 192; width: 176; height: 40
                        flat: true
                        text: row.index ? row.modelData : "Плоская"
                        font.family: "Inter"; font.pixelSize: 15; font.weight: Font.Medium
                        background: Private.FlatButtonBackground {
                            hovered: row.hoverState
                            pressed: false
                            checked: row.checkedState
                            focused: row.focusState
                        }
                    }
                }
            }
        }
    }
    Timer {
        running: true
        interval: 380
        onTriggered: win.contentItem.grabToImage(result => Qt.exit(result.saveToFile("interactions.png") ? 0 : 1))
    }
}
