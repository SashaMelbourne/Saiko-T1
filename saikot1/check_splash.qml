pragma ComponentBehavior: Bound
import QtQuick
import "../org.saiko.t1.dark/contents/splash" as Boot

Window {
    id: scene
    width: 520
    height: 300
    visible: true
    Boot.Splash { id: startup; anchors.fill: parent }
    Timer {
        repeat: true
        running: true
        interval: Math.max(100, startup.motion + 75)
        onTriggered: {
            if (startup.stage === 6) {
                Qt.quit()
                return
            }
            if (startup.stage >= 2) {
                stop()
                const step = startup.stage
                scene.contentItem.grabToImage(result => {
                    if (!result.saveToFile("splash-" + step + ".png")) Qt.exit(1)
                    startup.stage++
                    start()
                })
            } else startup.stage++
        }
    }
}
