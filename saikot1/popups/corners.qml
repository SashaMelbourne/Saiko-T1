import QtQuick
import org.kde.ksvg as KSvg

Window {
    id: screen
    readonly property var frames: JSON.parse(Qt.application.arguments.slice(-1)[0])
    visible: true
    color: "transparent"
    width: 6 * 200
    height: Math.ceil(frames.length / 6) * 96
    Repeater {
        model: screen.frames
        delegate: KSvg.FrameSvgItem {
            required property int index
            required property var modelData
            imagePath: modelData[0]
            prefix: modelData[1]
            x: (index % 6) * 200
            y: Math.floor(index / 6) * 96
            width: 196
            height: 92
        }
    }
    Timer {
        interval: 180
        running: true
        onTriggered: screen.contentItem.grabToImage(result => {
            result.saveToFile("corners.png")
            Qt.quit()
        })
    }
}
