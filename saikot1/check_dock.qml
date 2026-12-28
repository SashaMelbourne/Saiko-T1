pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.components as Plasma
import "../org.saiko.paneltype/contents/ui" as SaikoT1

Window {
    id: scene
    width: 140
    height: 48
    visible: true
    property bool loading: true
    property bool attached: true
    readonly property alias taskList: list
    SaikoT1.DockStartup { dock: scene.attached ? scene : null }
    Item {
        id: list
        anchors.fill: parent
        Item {
            id: row
            width: 48
            height: 48
            readonly property var model: ({IsStartup: scene.loading})
            property bool inPopup: false
            Loader {
                anchors.fill: parent
                function adjustMargin(): int { return 0 }
                Loader {
                    id: loader
                    anchors.fill: parent
                    active: row.model.IsStartup
                    sourceComponent: Plasma.BusyIndicator {}
                }
                Loader {
                    id: badge
                    width: 10
                    height: 10
                    sourceComponent: Rectangle { color: "white" }
                }
            }
        }
        Plasma.BusyIndicator { id: other; x: 65; width: 32; height: 32 }
    }
    Timer {
        property int step: 0
        interval: 65
        running: true
        repeat: true
        onTriggered: {
            const hidden = !!loader.item && !loader.item.visible
            const states = [hidden, !loader.item, hidden, loader.item?.visible,
                            hidden, loader.item?.visible, hidden]
            if (!states[step] || !badge.item?.visible || !other.visible) {
                console.error("Dock startup state failed", step)
                Qt.exit(1)
                return
            }
            switch (step++) {
            case 0: scene.loading = false; break
            case 1: scene.loading = true; break
            case 2: row.inPopup = true; break
            case 3: row.inPopup = false; break
            case 4: scene.attached = false; break
            case 5: scene.attached = true; break
            default: console.log("Dock startup check passed"); Qt.quit()
            }
        }
    }
}
