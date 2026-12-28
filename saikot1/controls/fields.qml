// Native search placeholders and typed replies on black and white wallpapers.
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.ksvg as KSvg
import org.kde.plasma.components as PC
import org.kde.plasma.extras as PE

Window {
    id: screen
    width: 720; height: 464; visible: true

    // Hold the real KSvg hover and focus layers at their final opacities.
    // Several fields cannot have activeFocus simultaneously.
    function showState(background, state) {
        background.children[0].opacity = (state & 1) ? 1 : 0
        background.children[1].opacity = (state & 2) ? 1 : 0
    }

    Repeater {
        model: ["#000000", "#ffffff"]
        delegate: Rectangle {
            required property int index
            required property string modelData
            x: index * 360
            width: 360; height: 464
            color: modelData

            KSvg.FrameSvgItem {
                x: 16; y: 16; width: 328; height: 432
                imagePath: "dialogs/background"
                Repeater {
                    model: 4
                    delegate: PE.SearchField {
                        required property int index
                        x: 16; y: 16 + 52 * index; width: 296; height: 36
                        placeholderText: "Найти приложение"
                        Component.onCompleted: screen.showState(background, index)
                    }
                }
                Repeater {
                    model: 4
                    delegate: PC.TextField {
                        required property int index
                        x: 16; y: 224 + 52 * index; width: 296; height: 36
                        text: ["Быстрый ответ", "Наведение", "Фокус", "Фокус и наведение"][index]
                        Component.onCompleted: screen.showState(background, index)
                    }
                }
            }
        }
    }

    Timer {
        interval: 450; running: true
        onTriggered: screen.contentItem.grabToImage(result => Qt.exit(result.saveToFile("fields.png") ? 0 : 1))
    }
}
