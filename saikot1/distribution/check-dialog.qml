import QtQuick
import org.kde.plasma.core as PlasmaCore

Item {
    PlasmaCore.Dialog { visible: false }
    Component.onCompleted: Qt.callLater(() => {
        console.log("SAIKOT1_DIALOG_READY")
        Qt.quit()
    })
}
