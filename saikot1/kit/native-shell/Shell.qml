pragma ComponentBehavior: Bound
import QtQuick
import "Tokens.js" as Tokens
import org.kde.ksvg as KSvg
import org.kde.plasma.components as PC
import org.kde.kirigami as Kirigami

Window {
    id: scene
    width: 896
    height: 520
    visible: true
    readonly property var spec: Tokens.tokens
    readonly property color ink: spec.color.text
    readonly property color accent: spec.color.accent

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "#3d4041" }
            GradientStop { position: 0.6; color: "#2b2c2d" }
            GradientStop { position: 1; color: "#333333" }
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: "#20ffffff" }
                GradientStop { position: 0.68; color: "#00000000" }
                GradientStop { position: 1; color: "#37000000" }
            }
        }
    }

    component Label: Text {
        color: scene.ink
        font.family: scene.spec.type.label
        font.pixelSize: 15
        font.weight: scene.spec.type.weight
        verticalAlignment: Text.AlignVCenter
    }
    component Caption: Label {
        color: "#e1e1e1"
        font.pixelSize: 13
        font.weight: Font.DemiBold
    }
    component Figure: Label {
        font.family: scene.spec.type.digits
        font.kerning: false
        font.features: ({ "tnum": 1 })
    }
    component Glyph: Kirigami.Icon {
        width: 21; height: width
        roundToIconSize: false
        isMask: true
        color: scene.ink
    }
    component Popup: Item {
        id: card
        property string asset: "dialogs/background"
        KSvg.FrameSvgItem {
            anchors.fill: parent
            anchors.margins: -10
            prefix: "shadow"
            imagePath: card.asset
        }
        KSvg.FrameSvgItem {
            anchors.fill: parent
            imagePath: card.asset
        }
    }

    Caption { x: 44; y: 33; text: "Всплывающее меню" }
    Popup {
        x: 42; y: 66; width: 394; height: 280
        Label { x: 18; y: 17; text: "Вывод звука"; font.pixelSize: 18; font.weight: Font.DemiBold }
        Glyph { anchors.right: parent.right; anchors.rightMargin: 18; y: 17; source: "configure" }
        Rectangle {
            x: 15; y: 55; width: parent.width - 30
            height: 1 / Screen.devicePixelRatio
            color: scene.spec.color.highlight
            opacity: scene.spec.alpha.divider
        }
        Repeater {
            model: [
                ["audio-headphones", "Наушники", "Bluetooth", "pressed"],
                ["audio-speakers", "Динамики", "Встроенное аудио", "hover"],
                ["video-display", "Монитор", "HDMI", "normal"]
            ]
            delegate: KSvg.FrameSvgItem {
                id: device
                required property var modelData
                required property int index
                imagePath: "widgets/listitem"
                prefix: modelData[3]
                x: 10; y: 68 + index * 68; width: 374; height: 62
                Image {
                    source: Qt.resolvedUrl("icons/devices/" + device.modelData[0] + ".png")
                    width: 34; height: width; x: 12; anchors.verticalCenter: parent.verticalCenter
                    mipmap: true
                }
                Label { x: 59; y: 10; text: device.modelData[1] }
                Label {
                    x: 59; y: 33; text: device.modelData[2]
                    font.pixelSize: 13; font.weight: Font.Normal; color: scene.spec.color.secondary
                }
                Glyph {
                    anchors.right: parent.right
                    anchors.rightMargin: 14
                    anchors.verticalCenter: parent.verticalCenter
                    source: "dialog-ok"
                    color: scene.accent
                    visible: device.index === 0
                }
            }
        }
    }

    Caption { x: 486; y: 33; text: "Индикатор громкости" }
    Popup {
        x: 484; y: 66; width: 370; height: 72
        Glyph { x: 19; width: 28; source: "audio-volume-high-symbolic"; anchors.verticalCenter: parent.verticalCenter }
        PC.ProgressBar { x: 62; width: 232; value: .68; anchors.verticalCenter: parent.verticalCenter }
        Figure { x: 308; text: "68 %"; anchors.verticalCenter: parent.verticalCenter }
    }
    Caption { x: 486; y: 191; text: "Подсказка" }
    Popup {
        x: 484; y: 224
        width: compact.implicitWidth + 2 * scene.spec.space.tooltip
        height: compact.implicitHeight + 2 * scene.spec.space.tooltip
        asset: "widgets/tooltip"
        CompactTip {
            id: compact
            anchors.centerIn: parent
            heading: "Мониторинг системы"
            detail: "Графики нагрузки за минуту, память и частоты"
        }
    }

    Caption { x: 44; y: 392; text: "Док" }
    KSvg.FrameSvgItem {
        x: 42; y: 425; width: 394; height: 48
        imagePath: "widgets/panel-background"
        prefix: "south"
        Repeater {
            model: [
                ["cachyos", ""], ["org.kde.dolphin", "focus"], ["firefox", "normal"],
                ["utilities-terminal", ""], ["org.telegram.desktop", "normal"],
                ["kate", ""], ["plasmadiscover", "progress"], ["gwenview", ""]
            ]
            delegate: Item {
                id: task
                required property int index
                required property var modelData
                x: 5+index*48; width: 48; height: 48
                KSvg.FrameSvgItem {
                    height: 48; width: task.modelData[1] === "progress" ? 27 : 48
                    imagePath: "widgets/tasks"
                    prefix: task.modelData[1] || "normal"
                    visible: task.modelData[1] !== ""
                }
                Image {
                    anchors.centerIn: parent; width: 34; height: width; mipmap: true
                    source: Qt.resolvedUrl("icons/apps/" + task.modelData[0] + ".png")
                }
            }
        }
    }
    Caption { x: 486; y: 392; text: "Панели" }
    KSvg.FrameSvgItem {
        x: 484; y: 431; width: 218; height: 36
        imagePath: "widgets/panel-background"; prefix: "north"
        Row {
            anchors.centerIn: parent; spacing: 7
            Label { text: "CPU"; opacity: .74; font.pixelSize: 13; height: 22 }
            Figure { text: "42,5 °C"; height: 22 }
            Label { text: "·"; color: scene.accent; height: 22 }
            Label { text: "GPU"; opacity: .74; font.pixelSize: 13; height: 22 }
            Figure { text: "48 °C"; height: 22 }
        }
    }
    KSvg.FrameSvgItem {
        x: 716; y: 431; width: 138; height: 36
        imagePath: "widgets/panel-background"; prefix: "north"
        Row {
            anchors.centerIn: parent; spacing: 7
            Glyph { source: "weather-overcast-symbolic"; width: 22 }
            Figure { text: "7 °C"; height: 22 }
            Label { text: "·"; color: scene.accent; height: 22 }
            Figure { text: "17:36"; height: 22 }
        }
    }

    Timer {
        interval: 670; running: true
        onTriggered: scene.contentItem.grabToImage(result => Qt.exit(result.saveToFile("screen.png") ? 0 : 1))
    }
}
