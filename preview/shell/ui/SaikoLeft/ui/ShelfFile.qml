// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami

// Always export the URI using copy semantics, even when the recipient is
// the same file manager that originally supplied it.
Item {
    id: tile
    required property url fileUrl
    required property string label
    required property string iconName
    required property bool thumbnail
    required property bool motion
    property int iconSize: 34
    property real arrival: 0
    property real offsetX: 0
    property real offsetY: 0
    readonly property bool hovered: hover.hovered || activeFocus
    signal activated()
    signal menu()
    signal removeRequested()
    signal navigate(int direction)
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: tile.activated()
    activeFocusOnTab: true
    Keys.onPressed: event => {
        switch (event.key) {
        case Qt.Key_Return: case Qt.Key_Enter: case Qt.Key_Space:
            if (!event.isAutoRepeat) tile.activated()
            break
        case Qt.Key_Menu: tile.menu(); break
        case Qt.Key_F10:
            if (event.modifiers !== Qt.ShiftModifier) return
            tile.menu()
            break
        case Qt.Key_Delete:
            if (!event.isAutoRepeat) tile.removeRequested()
            break
        case Qt.Key_Right: tile.navigate(1); break
        case Qt.Key_Left: tile.navigate(-1); break
        default: return
        }
        event.accepted = true
    }
    TapHandler {
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onTapped: (point, button) => button === Qt.RightButton ? tile.menu() : tile.activated()
    }
    HoverHandler { id: hover; cursorShape: Qt.OpenHandCursor }
    DragHandler {
        id: carry
        target: null
        acceptedButtons: Qt.LeftButton
        dragThreshold: 6
    }
    Drag.active: carry.active && !!fileUrl.toString()
    Drag.dragType: Drag.Automatic
    Drag.supportedActions: Qt.CopyAction
    Drag.proposedAction: Qt.CopyAction
    Drag.mimeData: ({ "text/uri-list": [tile.fileUrl.toString()] })
    Drag.hotSpot: Qt.point(16, 16)
    Drag.onDragStarted: fileShelf.outgoing = true
    Drag.onDragFinished: action => { fileShelf.outgoing = false }
    // A compact preview at output resolution keeps the full photo out
    // of the drag cursor. Capture on approach, never on a scroll or timer.
    property var preview
    onHoveredChanged: if (hovered && !preview) {
        art.grabToImage(result => { tile.preview = result }, Qt.size(48, 48))
    }
    onFileUrlChanged: preview = null
    Drag.imageSource: preview?.url ?? ""
    Item {
        id: art
        x: tile.arrival * tile.offsetX
        anchors.verticalCenterOffset: tile.arrival * tile.offsetY
        anchors.verticalCenter: parent.verticalCenter
        width: tile.iconSize
        height: width
        scale: !tile.motion ? 1 : tile.arrival !== 0 ? 1 - .32 * tile.arrival : carry.active ? .9 : tile.hovered ? 1.09 : 1
        opacity: carry.active ? .52 : Math.min(1,1 - tile.arrival)
        Behavior on scale {
            enabled: tile.motion && !tile.arrival
            NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
        }
        Kirigami.Icon {
            readonly property bool document: !tile.iconName || tile.iconName === "text-plain"
                || tile.iconName === "text-x-generic"
            visible: !tile.thumbnail || picture.status === Image.Error
            anchors.centerIn: parent
            width: parent.width * 1.25
            height: width
            scale: .80
            source: document ? "text-x-generic-symbolic" : tile.iconName
            isMask: document
            color: profile.theme === "light" ? "#202020" : "#f3f3f3"
            fallback: "text-x-generic"
            roundToIconSize: false
            animated: false
            smooth: true
        }
        Image {
            id: picture
            anchors.fill: parent
            fillMode: Image.PreserveAspectFit
            source: tile.thumbnail && tile.fileUrl.toString() ? "image://shelfpreview/" + encodeURIComponent(tile.fileUrl.toString()) : ""
            asynchronous: true
            autoTransform: true
            sourceSize: Qt.size(112,112)
            cache: false
            smooth: true
            mipmap: true
        }
    }
}
