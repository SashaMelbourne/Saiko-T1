pragma ComponentBehavior: Bound
import QtQuick
import org.kde.ksvg as KSvg

// Sample the same fallback sequence as TaskProgressOverlay, plus focus and hover.
Window {
    id: scene
    width: 276
    height: 56
    visible: true
    Rectangle { anchors.fill: parent; color: "#171717" }
    Row {
        x: 4
        y: 4
        Repeater {
            model: [0, 0.5, 1, -1, -2]
            Item {
                id: cell
                required property real modelData
                width: 54
                height: 48
                clip: true
                KSvg.FrameSvgItem {
                    id: frame
                    imagePath: Qt.resolvedUrl("../../saiko-t1-dock/widgets/tasks.svg").toString()
                    prefix: cell.modelData === -2 ? ["hover"] : cell.modelData === -1 ? ["focus"] :
                        ["south-progress", "progress", "south-hover", "hover"]
                    height: 48
                    width: 48 * (cell.modelData < 0 ? 1 : cell.modelData)
                    Component.onCompleted: {
                        if (!hasElementPrefix("progress") || !hasElementPrefix("hover") ||
                            (cell.modelData >= 0 && !usedPrefix.endsWith("progress"))) {
                            console.error("Task indicator missing", cell.modelData, usedPrefix)
                            Qt.exit(1)
                        }
                    }
                }
            }
        }
    }
    Timer {
        interval: 350
        running: true
        onTriggered: scene.contentItem.grabToImage(result => {
            if (!result.saveToFile("progress.png")) Qt.exit(1)
            else Qt.quit()
        })
    }
}
