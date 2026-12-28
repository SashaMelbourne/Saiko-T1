// Isolated KSvg comparison on the darkest and lightest possible wallpapers.
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.ksvg as KSvg
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PC
import org.kde.kirigami as Kirigami

Window {
    id: screen
    width: 800
    height: 520
    visible: true

    component Caption: PC.Label {
        font.family: "Inter"
        font.pointSize: 11
        font.weight: Font.Medium
        verticalAlignment: Text.AlignVCenter
    }

    component Symbol: Kirigami.Icon {
        width: 20
        height: 20
        roundToIconSize: false
        isMask: true
        color: Kirigami.Theme.textColor
    }

    component Plate: Item {
        id: card
        property string asset: "dialogs/background"
        KSvg.FrameSvgItem {
            imagePath: card.asset
            prefix: "shadow"
            anchors.fill: parent
            anchors.margins: -10
        }
        KSvg.FrameSvgItem { imagePath: card.asset; anchors.fill: parent }
    }

    Repeater {
        model: ["#000000", "#ffffff"]
        delegate: Rectangle {
            required property int index
            required property string modelData
            x: index * 400
            width: 400
            height: 520
            color: modelData

            KSvg.FrameSvgItem {
                x: 24; y: 20; width: 352; height: 36
                imagePath: "widgets/panel-background"; prefix: "north"
                Caption { x: 18; height: 36; text: "Суббота, 12:45" }
                Row {
                    x: 208; y: 8; spacing: 14
                    Symbol { source: "audio-volume-high-symbolic" }
                    Symbol { source: "network-wireless-symbolic" }
                    Symbol { source: "battery-good-symbolic" }
                    Symbol { source: "go-down-symbolic" }
                }
            }
            Plate {
                x: 24; y: 72; width: 352; height: 288
                Caption { x: 18; y: 16; text: "Быстрые настройки"; font.pointSize: 13 }
                PC.TextField { x: 18; y: 48; width: 316; height: 36; text: "Поиск устройств" }
                KSvg.FrameSvgItem {
                    x: 10; y: 94; width: 332; height: 42
                    imagePath: "widgets/viewitem"; prefix: "selected"
                    Symbol { x: 10; y: 11; source: "audio-headphones-symbolic" }
                    Caption { x: 42; height: 42; text: "Наушники" }
                    PC.Switch { x: 270; anchors.verticalCenter: parent.verticalCenter; checked: true }
                }
                PC.CheckBox { x: 18; y: 145; text: "Показывать уведомления"; checked: true }
                PC.Slider { x: 18; y: 184; width: 310; value: .65 }
                PC.ProgressBar { x: 18; y: 232; width: 316; value: .72 }
                Caption { x: 18; y: 250; text: "Загрузка"; font.pointSize: 10 }
                Caption { x: 288; y: 250; text: "72 %"; font.pointSize: 10 }
            }
            Plate {
                x: 24; y: 376; width: 278; height: 58
                asset: "widgets/tooltip"
                Caption { x: 10; y: 8; text: "Громкость звука" }
                Caption { x: 10; y: 31; text: "Встроенные динамики · 72 %"; opacity: .86; font.pointSize: 10 }
            }
            KSvg.FrameSvgItem {
                x: 24; y: 452; width: 352; height: 48
                imagePath: "widgets/panel-background"; prefix: "south"
                Repeater {
                    model: ["focus", "normal", "progress", "hover"]
                    delegate: KSvg.FrameSvgItem {
                        required property int index
                        required property string modelData
                        x: 72 + 52*index; width: 48; height: 48
                        imagePath: "widgets/tasks"; prefix: modelData
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: 32; height: 32
                            source: ["cachyos", "org.kde.dolphin", "firefox", "utilities-terminal"][parent.index]
                        }
                    }
                }
            }
        }
    }
    Timer {
        interval: 600; running: true
        onTriggered: screen.contentItem.grabToImage(result => Qt.exit(result.saveToFile("preview.png") ? 0 : 1))
    }
}
