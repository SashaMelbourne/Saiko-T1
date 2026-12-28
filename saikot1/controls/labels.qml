pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PC
import org.kde.ksvg as KSvg
Window {
    id: win
    visible: true
    width: 672; height: 680
    Repeater {
        model: ["#000000","#ffffff"]
        Rectangle {
            required property string modelData
            required property int index
            x: width * index; width: 336; height: 680
            color: modelData
            KSvg.FrameSvgItem { anchors.fill: parent; imagePath: "dialogs/background" }
            Column {
                x: 24; y: 20; spacing: 8
                PC.Label { height: 32; width: 288; text: "Основной текст"; verticalAlignment: Text.AlignVCenter }
                PC.Label { height: 32; width: 288; text: "Второстепенная подпись"; verticalAlignment: Text.AlignVCenter; color: Kirigami.Theme.disabledTextColor }
                PC.Label { height: 32; width: 288; text: "Неактивная подпись"; verticalAlignment: Text.AlignVCenter; enabled: false }
                PC.CheckBox { height: 32; width: 288; text: "Недоступный флажок"; enabled: false; checked: true }
                PC.RadioButton { height: 32; width: 288; text: "Недоступный вариант"; enabled: false; checked: true }
                PC.Switch { height: 32; width: 288; text: "Неактивная настройка"; enabled: false; checked: true }
                PC.Button { height: 32; width: 288; text: "Недоступная кнопка"; enabled: false }
                PC.ComboBox { height: 32; width: 288; model: ["Недоступный список"]; enabled: false }
                PC.TextField { height: 32; width: 288; placeholderText: "Название устройства" }
                PC.TextField { height: 32; width: 288; text: "Недоступное поле"; enabled: false }
                PC.TextArea { height: 32; width: 288; placeholderText: "Описание устройства" }
                PC.SpinBox { height: 32; width: 288; from: 0; to: 99999; value: 12345; enabled: false }
                PC.MenuItem { height: 32; width: 288; text: "Недоступный пункт"; enabled: false }
                PC.MenuItem { height: 32; width: 288; text: "Активный пункт" }
                PC.Button { height: 32; width: 288; text: "Кнопка" }
                PC.ComboBox { height: 32; width: 288; model: ["Активный список"] }
            }
        }
    }
    Timer {
        running: true
        interval: 380
        onTriggered: win.contentItem.grabToImage(result => Qt.exit(result.saveToFile("labels.png") ? 0 : 1))
    }
}
