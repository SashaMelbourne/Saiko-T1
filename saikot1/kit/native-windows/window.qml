import QtQuick
import org.kde.kwin.private.kdecoration as KDecoration

Window {
    id: scene
    width: 920; height: 590
    visible: true
    color: "#363636"
    Rectangle { anchors.fill: parent; color: scene.color }
    KDecoration.Bridge { id: bridgeItem; plugin: "org.kde.breeze"; theme: "Breeze" }
    KDecoration.Settings { id: prefs; bridge: bridgeItem.bridge; borderSizesIndex: 0 }
    KDecoration.Decoration {
        anchors.fill: parent
        bridge: bridgeItem.bridge
        settings: prefs
        drawBackground: true
        windowColor: scene.palette.window
        Component.onCompleted: {
            client.caption = "Документы — Dolphin"
            client.iconName = "org.kde.dolphin"
            client.active = true
        }
    }
    Image {
        x: 42.4; y: 62.4; width: 836; height: 478
        source: "body.png"
        smooth: false
    }
    Timer {
        interval: 450; running: true
        onTriggered: scene.contentItem.grabToImage(result => {
            result.saveToFile("window.png")
            Qt.quit()
        })
    }
}
