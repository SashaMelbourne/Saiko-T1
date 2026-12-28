pragma ComponentBehavior: Bound
import QtQuick
import org.kde.ksvg as KSvg
import org.kde.plasma.components as PC

Window {
    id: screen
    width: 720; height: 600; visible: true

    Repeater {
        model: ["#000000", "#ffffff"]
        delegate: Rectangle {
            required property int index
            required property string modelData
            x: index * 360
            width: 360; height: 600
            color: modelData
            KSvg.FrameSvgItem {
                x: 8; y: 8; width: 344; height: 212
                imagePath: "widgets/background"; prefix: "blurred"
                KSvg.FrameSvgItem {
                    x: 8; y: 8; width: 328; height: 44
                    imagePath: "widgets/plasmoidheading"; prefix: "header"
                    PC.Label { x: 16; y: 11; text: "Устройства"; font.weight: Font.DemiBold }
                }
                Repeater {
                    model: 3
                    KSvg.FrameSvgItem {
                        required property int index
                        x: 16; y: 60 + 44*index; width: 312; height: 40
                        imagePath: "widgets/listitem"
                        prefix: index > 0 ? "pressed" : "hover"
                        KSvg.FrameSvgItem {
                            anchors.fill: parent; imagePath: "widgets/listitem"; prefix: "hover"; visible: parent.index === 2
                        }
                        PC.Label {x: 8; y: 10; text: ["Наведение", "Выбранный пункт", "Выбор и наведение"][parent.index]}
                    }
                }
            }

            KSvg.FrameSvgItem {
                x: 16; y: 226; width: 328; height: 132
                imagePath: "dialogs/background"
                PC.Label {x:16; y:14; text:"Уведомления"; font.weight: Font.DemiBold}
                PC.Label {x:16; y:44; text:"Копирование файлов"}
                PC.ProgressBar {x:16; y:76; width:296; height:6; value:.67}
                KSvg.FrameSvgItem {
                    x:0; y:94; width:328; height:38
                    imagePath: "widgets/plasmoidheading"; prefix: "footer"
                    PC.Label {x:16; y:10; text:"История"}
                }
            }
            KSvg.FrameSvgItem {
                x: 8; y: 366; width: 344; height: 144
                imagePath: "widgets/background"
                PC.ToolBar {
                    x:8; y:8; width:328; height:40
                    PC.Label {x:12; y:6; text:"Рабочие столы"}
                }
                Repeater {
                    model: 3
                    KSvg.FrameSvgItem {
                        required property int index
                        x: 24 + index*104; y:66; width:88; height:48
                        imagePath: "widgets/pager"; prefix: ["normal","hover","active"][index]
                        PC.Label { anchors.centerIn: parent; text: String(parent.index+1) }
                    }
                }
            }
            KSvg.FrameSvgItem {
                x: 16; y: 516; width: 328; height: 56
                imagePath: "widgets/tooltip"
                PC.Label {x:16; y:18; text:"Показать рабочий стол"}
            }
        }
    }

    Timer {
        interval: 280; running: true
        onTriggered: screen.contentItem.grabToImage(result => Qt.exit(result.saveToFile("widgets.png") ? 0 : 1))
    }
}
