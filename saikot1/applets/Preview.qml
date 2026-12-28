// Exercise the same decoration role and icon size as Plasma's AppletDelegate.
import QtQuick
import org.kde.plasma.private.shell
import org.kde.kirigami as Kirigami

Window {
    id: win
    visible: true
    readonly property bool light: Qt.application.arguments.includes("--Light")
    readonly property int cell: Kirigami.Units.iconSizes.enormous + 20
    width: 10 * cell + 24
    height: Math.ceil(items.count / 10) * cell + 24
    WidgetExplorer { id: explorer }
    Rectangle {
        id: sheet
        anchors.fill: parent
        color: win.light ? "#efefef" : "#1b1c20"
        Grid {
            anchors.centerIn: parent
            columns: 10
            Repeater {
                id: items
                model: explorer.widgetsModel
                delegate: Item {
                    width: win.cell
                    height: width
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        width: Kirigami.Units.iconSizes.enormous
                        height: width
                        source: model.decoration
                    }
                    Component.onCompleted: console.info("WIDGET", model.pluginName, model.decoration)
                }
            }
        }
    }
    Timer {
        interval: 850
        running: true
        onTriggered: sheet.grabToImage(result => {
            const file = win.light ? "Widgets-Light.png" : "Widgets-Dark.png"
            Qt.exit(items.count && result.saveToFile(file) ? 0 : 1)
        })
    }
}
