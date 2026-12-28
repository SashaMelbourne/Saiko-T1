pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.components as PC
import org.kde.ksvg as KSvg

Window {
    id: screen
    visible: true
    width: 4 * Math.ceil(Math.max(560, combo.x + combo.width + 32, save.x + save.width + 32) / 4)
    height: 372
    property bool adaptive: false
    function showItems() { combo.popup.open() }
    function closeItems() { combo.popup.close() }
    function item(i) { return combo.popup.contentItem.itemAtIndex(i) }
    color: "transparent"
    property string face: "Inter"
    property int points: 10
    readonly property font sample: Qt.font({family: face, pointSize: points})

    KSvg.FrameSvgItem { anchors.fill: parent; imagePath: "dialogs/background" }
    component Caption: PC.Label {
        font.family: "Inter"
        font.pixelSize: 14
        height: 32
        verticalAlignment: Text.AlignVCenter
    }
    Caption {
        x: 32; y: 20
        text: "Звук"
        font.pixelSize: 22
        font.weight: Font.DemiBold
    }
    Caption {
        anchors.right: parent.right; anchors.rightMargin: 32
        y: 20
        text: screen.face + "  ·  " + screen.points + " пт  ·  " + (screen.adaptive ? "По содержимому" : "Фиксированная ширина")
    }
    PC.TextField {
        id: field
        objectName: "field"
        x: 32; y: 76; width: screen.adaptive ? Math.max(216, implicitWidth) : 216; height: 36
        font: screen.sample
        text: "Домашние наушники"
    }
    PC.ComboBox {
        id: combo
        objectName: "combo"
        x: field.x + field.width + 16; y: 76; width: screen.adaptive ? Math.max(264, implicitWidth) : 264; height: 36
        font: screen.sample
        model: ["Встроенные динамики", "Наушники"]
    }
    PC.TextField {
        id: prompt
        objectName: "prompt"
        x: 32; y: 128; width: screen.adaptive ? Math.max(168, implicitWidth) : 168; height: 36
        font: screen.sample
        placeholderText: "Поиск устройств"
    }
    PC.Button {
        id: play
        objectName: "play"
        x: prompt.x + prompt.width + 16; y: 128; width: screen.adaptive ? Math.max(168, implicitWidth) : 168; height: 36
        font: screen.sample
        icon.name: "audio-volume-high-symbolic"
        text: "Проверить звук"
    }
    PC.Button {
        id: save
        objectName: "save"
        x: play.x + play.width + 16; y: 128; width: screen.adaptive ? Math.max(128, implicitWidth) : 128; height: 36
        font: screen.sample
        text: "Сохранить"
    }
    KSvg.SvgItem {
        x: 32; y: 188; width: screen.width - 64; height: 1
        imagePath: "widgets/line"
        elementId: "horizontal-line"
    }
    PC.RadioButton {
        objectName: "stereo"
        x: 32; y: 204; width: screen.adaptive ? Math.max(152, implicitWidth) : 152; height: 36
        font: screen.sample
        spacing: 10
        text: "Стерео"
        checked: true
    }
    PC.RadioButton {
        objectName: "mono"
        x: 216; y: 204; width: screen.adaptive ? Math.max(168, implicitWidth) : 168; height: 36
        font: screen.sample
        spacing: 10
        text: "Моно"
    }
    PC.Switch {
        objectName: "switch"
        x: 32; y: 256; width: screen.adaptive ? Math.max(264, implicitWidth) : 264; height: 36
        font: screen.sample
        spacing: 10
        checked: true
        text: "Звуки уведомлений"
    }
    PC.CheckBox {
        objectName: "check"
        x: 32; y: 308; width: screen.adaptive ? Math.max(496, implicitWidth) : 496; height: 36
        font: screen.sample
        spacing: 10
        checked: true
        text: "Приглушать музыку во время звонков"
    }
}
