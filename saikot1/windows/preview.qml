// Native Breeze decoration preview, rendered with KWin's own KCM component.
import QtQuick
import org.kde.kwin.private.kdecoration as KDecoration

Window {
    id: scene
    width: 724; height: 268
    visible: true
    color: "#292929"
    Rectangle { anchors.fill: parent; color: scene.color }

    KDecoration.Bridge { id: bridgeItem; plugin: "org.kde.breeze"; theme: "Breeze" }
    KDecoration.Settings {
        id: prefs
        bridge: bridgeItem.bridge
        borderSizesIndex: Number(Qt.application.arguments.slice(-1)[0])
    }

    KDecoration.Decoration {
        x: 4; y: 1; width: 528; height: 184
        bridge: bridgeItem.bridge
        settings: prefs
        drawBackground: true
        windowColor: scene.palette.window
        Component.onCompleted: {
            client.caption = "Настройки терминала — Konsole"
            client.iconName = "utilities-terminal"
            client.active = false
        }
    }

    KDecoration.Decoration {
        x: 190; y: 75; width: 528; height: 184
        bridge: bridgeItem.bridge
        settings: prefs
        drawBackground: true
        windowColor: scene.palette.window
        Component.onCompleted: {
            client.caption = "Домашняя папка — Dolphin"
            client.iconName = "org.kde.dolphin"
            client.active = true
        }
    }

    Timer {
        interval: 450
        running: true
        onTriggered: scene.contentItem.grabToImage(result => {
            result.saveToFile("windows.png")
            Qt.quit()
        })
    }
}
