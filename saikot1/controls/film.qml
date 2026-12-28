pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import org.kde.plasma.components as PC

// Rendered offscreen. These values belong to the demonstration only.
Window {
    id: scene
    width: 560
    height: 360
    color: "transparent"
    visible: true
    property int frame: 0
    property bool backdrop: true
    property bool controlsVisible: true

    function ease(start: int, end: int): real {
        const t = Math.max(0, Math.min(1, (frame - start) / (end - start)))
        return t * t * (3 - 2 * t)
    }

    KSvg.FrameSvgItem {
        anchors.fill: parent
        visible: scene.backdrop
        imagePath: "dialogs/background"
    }

    component Caption: PC.Label {
        font.family: "Inter"
        font.pixelSize: 16
        font.weight: Font.Medium
        verticalAlignment: Text.AlignVCenter
        height: 36
    }
    component Channel: PC.RadioButton {
        height: 36
        spacing: 10
        font.family: "Inter"
        font.pixelSize: 16
    }

    Item {
        anchors.fill: parent
        visible: scene.controlsVisible

        Caption {
            x: 32; y: 22
            text: "Звук"
            font.pixelSize: 25
            font.weight: Font.DemiBold
        }
        PC.RoundButton {
            x: 492; y: 22
            width: 36; height: 36
            icon.name: "configure-symbolic"
            icon.width: 20; icon.height: 20
            Accessible.name: "Настройки звука"
        }
        Caption { x: 32; y: 80; text: "Устройство вывода" }
        PC.ComboBox {
            x: 264; y: 80
            width: 264; height: 36
            model: ["Наушники", "Встроенные динамики"]
            font.family: "Inter"
            font.pixelSize: 15
            leftPadding: 12
            rightPadding: 36
        }
        Kirigami.Icon {
            x: 32; y: 136
            width: 24; height: 24
            source: volume.value < .50 ? "audio-volume-medium-symbolic" : "audio-volume-high-symbolic"
        }
        PC.Slider {
            id: volume
            x: 76; y: 138
            width: 368
            value: .34 + .38 * scene.ease(14, 53)
            Accessible.name: "Громкость"
        }
        Caption {
            x: 454; y: 130
            width: 74
            horizontalAlignment: Text.AlignRight
            font.features: { "tnum": 1 }
            text: Math.round(volume.value * 100) + " %"
        }
        KSvg.SvgItem {
            x: 32; y: 186
            width: 496; height: 1
            imagePath: "widgets/line"
            elementId: "horizontal-line"
        }
        Caption { x: 32; y: 204; text: "Режим" }
        Row {
            anchors.right: parent.right; anchors.rightMargin: 32; y: 204; spacing: 28
            Channel { text: "Стерео"; checked: true }
            Channel { text: "Моно" }
        }
        Caption { x: 32; y: 252; text: "Звуки уведомлений" }
        PC.Switch {
            x: 490; y: 252
            height: 36
            checked: scene.frame >= 65
            Accessible.name: "Звуки уведомлений"
        }
        PC.CheckBox {
            x: 32; y: 300
            height: 36; spacing: 10
            checked: scene.frame >= 95
            text: "Приглушать музыку во время звонков"
            font.family: "Inter"
            font.pixelSize: 16
        }
    }
}
