// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

Window {
    id: preview
    required property string kind
    required property url localFile
    required property bool lightMode
    required property string textBody
    required property bool truncated
    required property size picture
    readonly property color ink: lightMode ? "#191919" : "#f6f6f6"
    readonly property color hover: lightMode ? "#0f000000" : "#0fffffff"
    readonly property int duration: Math.min(150, Kirigami.Units.shortDuration)
    readonly property bool failure: media.status === Loader.Error || (media.item?.failed ?? false)
    readonly property string info: failure ? "" : (media.item?.info ?? "")
    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    readonly property real maxWidth: Math.min(kind === "text" ? 760 : kind === "pdf" ? 610 : 920,
                                              Math.floor(Screen.width * .76))
    readonly property real maxHeight: Math.min(720, Math.floor(Screen.height * .76))
    readonly property bool sizedImage: kind === "image" && picture.width > 0 && picture.height > 0
    readonly property real zoom: sizedImage ? Math.min((maxWidth - 36) / picture.width,
            (maxHeight - header.height - 36) / picture.height) : 1
    width: sizedImage ? Math.min(maxWidth, Math.max(328, Math.round(picture.width * zoom) + 36)) : maxWidth
    height: sizedImage ? Math.min(maxHeight, Math.max(230, Math.round(picture.height * zoom) + header.height + 36)) : maxHeight
    Shortcut { sequence: "Space"; onActivated: preview.close() }
    Shortcut { sequence: "Escape"; onActivated: preview.close() }
    Rectangle {
        anchors.fill: parent
        radius: 20
        color: preview.lightMode ? "#e6fafafa" : "#de171717"
        border.width: 1
        border.color: preview.lightMode ? "#80ffffff" : "#1affffff"
        Item {
            id: header
            anchors { top: parent.top; left: parent.left; right: parent.right; margins: 10 }
            height: Math.max(34, filename.implicitHeight)
            DragHandler {
                target: null
                onActiveChanged: if (active) preview.startSystemMove()
            }
            Text {
                id: filename
                anchors.centerIn: parent
                width: Math.max(0, header.width - 92)
                color: preview.ink
                text: preview.title
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                maximumLineCount: 1
                font.weight: Font.Medium
                horizontalAlignment: Text.AlignHCenter
            }
            Controls.ToolButton {
                id: closeButton
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                width: 34
                height: 34
                focusPolicy: Qt.NoFocus
                Accessible.name: Qt.locale().name.split("_")[0] === "ru" ? "Закрыть" : "Close"
                onClicked: preview.close()
                background: Rectangle {
                    radius: width / 2
                    color: preview.hover
                    opacity: closeButton.down ? 1 : closeButton.hovered ? .9 : .4
                    Behavior on opacity { NumberAnimation { duration: preview.duration; easing.type: Easing.OutCubic } }
                }
                contentItem: Item {
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        width: 16
                        height: 16
                        source: "window-close-symbolic"
                        color: preview.ink
                    }
                }
            }
        }
        Loader {
            id: media
            anchors {
                top: header.bottom; bottom: parent.bottom; left: parent.left; right: parent.right
                topMargin: 8; bottomMargin: meta.visible ? meta.height + 24 : 18
                leftMargin: 18; rightMargin: 18
            }
            clip: true
            visible: !preview.failure
            Component.onCompleted: {
                if (preview.kind === "text") sourceComponent = textPreview
                else if (preview.kind === "image") sourceComponent = imagePreview
                else setSource(preview.kind === "video" ? "Movie.qml" : "Document.qml", { localFile: preview.localFile })
            }
        }
        Text {
            id: meta
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 11 }
            visible: text.length > 0
            text: preview.info
            textFormat: Text.PlainText
            color: preview.ink
            opacity: .8
            font.features: ({ "tnum": 1 })
        }
        Text {
            anchors.centerIn: parent
            visible: preview.failure
            text: Qt.locale().name.split("_")[0] === "ru" ? "Просмотр недоступен" : "Preview unavailable"
            color: preview.ink
        }
    }
    Component {
        id: imagePreview
        Image {
            readonly property bool failed: status === Image.Error
            source: preview.localFile
            asynchronous: true
            autoTransform: true
            sourceSize: Qt.size(1920, 1440)
            fillMode: Image.PreserveAspectFit
            cache: false
        }
    }
    Component {
        id: textPreview
        Flickable {
            id: scroll
            readonly property string info: !preview.truncated ? "" : Qt.locale().name.split("_")[0] === "ru"
                ? "Первые 256 КБ" : "First 256 KB"
            contentWidth: width
            contentHeight: body.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            Controls.ScrollBar.vertical: Controls.ScrollBar {}
            Text {
                id: body
                x: 10
                width: scroll.width - 26
                text: preview.textBody
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: preview.ink
                font.family: Kirigami.Theme.fixedWidthFont.family
                lineHeight: 1.18
            }
            Shortcut { sequence: "PgDown"; onActivated: scroll.contentY = Math.max(0, Math.min(scroll.contentY + scroll.height * .9, scroll.contentHeight - scroll.height)) }
            Shortcut { sequence: "PgUp"; onActivated: scroll.contentY = Math.max(0, scroll.contentY - scroll.height * .9) }
        }
    }
}
