pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PC
import org.kde.plasma.extras as Extras
import org.kde.ksvg as KSvg
import "private" as Private

Window {
    id: root
    width: 896
    height: 568
    visible: true
    readonly property string family: "Inter"
    readonly property color ink: "#f3f3f3"
    readonly property color muted: "#b5b5b5"
    readonly property color accent: "#64dbce"
    component Label: Text {
        font.family: root.family
        font.pixelSize: 14
        font.weight: Font.Medium
        color: root.ink
        verticalAlignment: Text.AlignVCenter
    }
    component Divider: Rectangle {
        x: 36; width: root.width - 72; height: 1
        color: "#ffffff"; opacity: .105
    }
    component Heading: Label {
        height: 24
        font.pixelSize: 17
        font.weight: Font.DemiBold
    }
    Rectangle { anchors.fill: parent; color: "#1b1b1b" }
    Label {
        x: 36; y: 24; height: 40
        text: "Элементы управления"
        font.pixelSize: 25
        font.weight: Font.DemiBold
    }
    Label {
        anchors.right: parent.right; anchors.rightMargin: 36
        y: 24; height: 40
        text: "Plasma 6   ·   125 %"
        font.pixelSize: 13
        color: root.muted
    }
    Divider { y: 84 }
    Label { x: 36; y: 144; height: 36; text: "Кнопка" }
    Label { x: 36; y: 196; height: 36; text: "Поле ввода" }
    Repeater {
        model: ["По умолчанию", "Наведение", "Фокус", "Недоступно"]
        Item {
            id: column
            required property int index
            required property string modelData
            width: 168; height: 140
            x: 164 + index * 176; y: 104
            Label {
                width: parent.width; height: 28
                horizontalAlignment: Text.AlignHCenter
                text: column.modelData; color: root.muted
            }
            PC.Button {
                id: button
                width: parent.width; height: 36; y: 40
                text: "Сохранить"
                font.family: root.family
                font.pixelSize: 14
                font.weight: Font.Medium
                enabled: column.index !== 3
                padding: 6
                background: Private.RaisedButtonBackground {
                    checked: false
                    pressed: false
                    hovered: column.index === 1
                    focused: column.index === 2
                    opacity: button.enabled ? 1 : .5
                }
            }
            PC.TextField {
                width: parent.width; height: 36; y: 92
                leftPadding: 12
                text: "Документы"
                font.family: root.family
                font.pixelSize: 14
                enabled: column.index !== 3
                KSvg.FrameSvgItem {
                    anchors.fill: parent
                    visible: column.index === 1 || column.index === 2
                    imagePath: "widgets/lineedit"
                    prefix: column.index === 1 ? "hover" : "focusframe"
                }
            }
        }
    }

    Divider { y: 268 }
    Heading { x: 36; y: 294; text: "Флажки" }
    Heading { x: 310; y: 294; text: "Переключатели" }
    Heading { x: 592; y: 294; text: "Прокрутка" }

    Repeater {
        model: ["Включить подпапки", "Заменить файлы", "Удалить оригиналы"]
        PC.CheckBox {
            required property int index
            required property string modelData
            x: 36; y: 332 + 40*index
            height: 36; width: 246
            checked: index === 0
            enabled: index !== 2
            text: modelData
            font.family: root.family
            font.pixelSize: 14
        }
    }
    Repeater {
        model: ["Уведомления", "Автоэкспорт", "Облачная копия"]
        Item {
            id: row
            required property int index
            required property string modelData
            x: 310; y: 332 + 40*index
            height: 36; width: 224
            Label {
                height: row.height; text: row.modelData
                font.weight: Font.Normal; opacity: row.index === 2 ? .5 : 1
            }
            PC.Switch {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                height: 32
                checked: row.index === 0
                enabled: row.index !== 2
                Accessible.name: row.modelData
                // Software Qt Quick clips the disabled switch to its layer before antialiasing.
                Component.onCompleted: if (!enabled) indicator.layer.enabled = false
            }
        }
    }
    Item {
        x: 584; y: 330; width: 280; height: 120
        ListView {
            anchors.fill: parent
            clip: true
            model: ["Документы", "Изображения", "Загрузки", "Музыка", "Архив", "Проекты", "Папки"]
            delegate: Item {
                id: entry
                required property int index
                required property string modelData
                width: 252; height: 40
                Extras.Highlight {
                    anchors.fill: parent; anchors.margins: 2
                    hovered: false; pressed: true; visible: entry.index === 1
                }
                Image {
                    x: 10; width: 24; height: 24
                    anchors.verticalCenter: parent.verticalCenter
                    source: "icons/folder-" + ["documents","pictures","download","music"][entry.index % 4] + ".png"
                }
                Label {
                    height: entry.height; x: 44
                    text: entry.modelData; font.weight: Font.Normal
                }
            }
            PC.ScrollBar.vertical: PC.ScrollBar { policy: PC.ScrollBar.AlwaysOn }
        }
    }
    Divider { y: 476 }
    Label { x: 36; y: 504; height: 36; text: "Экспорт файлов"; font.pixelSize: 16; font.weight: Font.DemiBold }
    PC.Button {
        x: 572; y: 504; width: 116; height: 36
        flat: true; text: "Отмена"
        font.family: root.family; font.pixelSize: 14
    }
    PC.Button {
        x: 700; y: 504; width: 160; height: 36
        text: "Экспортировать"
        font.family: root.family; font.pixelSize: 14; font.weight: Font.DemiBold
    }
    Timer {
        interval: 600; running: true
        onTriggered: root.contentItem.grabToImage(img => {
            if (!img.saveToFile("controls.png")) Qt.exit(1)
            else Qt.quit()
        })
    }
}
