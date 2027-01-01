// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.private.clipboard as Klipper

Item {
    id: source
    property bool ready: false
    Component.onCompleted: Qt.callLater(() => { source.ready = true })
    Klipper.HistoryModel {
        id: clipboard
        onRowsInserted: (parent, first, last) => {
            if (source.ready && first === 0) settle.restart()
        }
    }
    // The local PNG is written by Klipper after its row is inserted.
    Timer { id: settle; interval: 180; onTriggered: fileShelf?.copiedImage(clipboard) }
}
