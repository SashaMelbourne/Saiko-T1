// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import QtQuick.Shapes as Shapes
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.plasma.private.mpris as Mpris

Item {
    id: root
    property color ink: palette.windowText
    property color feedbackInk: ink
    property bool wheelEnabled: true
    property real maxHeight: Infinity
    readonly property int controlsHeight: 34
    readonly property bool russian: Qt.locale().name.split("_")[0] === "ru"
    readonly property var player: media.currentPlayer
    readonly property bool playing: player?.playbackStatus === Mpris.PlaybackStatus.Playing
    readonly property bool available: playing || player?.playbackStatus === Mpris.PlaybackStatus.Paused
    readonly property string title: singleLine(player?.track) || singleLine(player?.identity)
    readonly property string artist: singleLine(player?.artist)
    readonly property bool showTitle: title.length > 0 && maxHeight >= controlsHeight + column.spacing + track.implicitHeight
    readonly property bool showArtist: showTitle && artist.length > 0 && artist !== title
        && maxHeight >= controlsHeight + 2 * column.spacing + track.implicitHeight + byline.implicitHeight
    readonly property int artSize: Math.floor(Math.min(66, maxHeight - controlsHeight - 5 - column.spacing
        - (showTitle ? track.implicitHeight + column.spacing : 0)
        - (showArtist ? byline.implicitHeight + column.spacing : 0)))
    readonly property bool showControls: available && maxHeight >= controlsHeight
    visible: showControls
    implicitHeight: showControls ? column.implicitHeight : 0

    function singleLine(value: string): string {
        return (value ?? "").replace(/\s+/g, " ").trim()
    }

    Mpris.Mpris2Model { id: media }

    component Label: Text {
        width: root.width
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        maximumLineCount: 1
        textFormat: Text.PlainText
        color: root.ink
        font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
    }

    component Transport: T.AbstractButton {
        id: button
        required property int direction
        width: Math.min(40, Math.floor(root.width / 3))
        height: root.controlsHeight
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        opacity: enabled ? 1 : .4
        background: Rectangle {
            radius: height / 2
            color: root.feedbackInk
            opacity: button.down ? .2 : button.visualFocus ? .15 : button.hovered ? .085 : 0
        }
        contentItem: Item {
            // Same filled transport symbols as org.saiko.player.
            Shapes.Shape {
                anchors.centerIn: parent
                preferredRendererType: Shapes.Shape.CurveRenderer
                width: 24
                height: 24
                scale: (button.direction ? 17 : 21) / 24
                transform: Scale { origin.x: 12; xScale: button.direction > 0 ? -1 : 1 }
                Shapes.ShapePath {
                    strokeColor: "transparent"
                    fillColor: root.ink
                    PathSvg {
                        path: button.direction !== 0
                            ? "M4 6q0-2 2-2t2 2v12q0 2-2 2t-2-2Z M20 5.9q0-2.5-2.1-1L9.2 11q-1.6 1 0 2l8.7 6.1q2.1 1.5 2.1-1Z"
                            : root.playing
                              ? "M5.5 5.5q0-1.5 1.5-1.5h1.7q1.5 0 1.5 1.5v13q0 1.5-1.5 1.5H7q-1.5 0-1.5-1.5Z M13.8 5.5q0-1.5 1.5-1.5H17q1.5 0 1.5 1.5v13q0 1.5-1.5 1.5h-1.7q-1.5 0-1.5-1.5Z"
                              : "M6.5 5.1q0-2.7 2.4-1.4l11 6.9q2.2 1.4 0 2.8l-11 6.9q-2.4 1.3-2.4-1.4Z"
                    }
                }
            }
        }
        Keys.onReturnPressed: event => { if (!event.isAutoRepeat) clicked() }
        Keys.onEnterPressed: event => { if (!event.isAutoRepeat) clicked() }
    }

    Column {
        id: column
        width: root.width
        spacing: 3
        Item {
            visible: root.artSize >= 28
            width: parent.width
            height: Math.max(0, root.artSize + 5)
            Kirigami.ShadowedImage {
                id: cover
                objectName: "compactCover"
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.max(0, root.artSize)
                height: width
                radius: Math.min(12, width / 4)
                asynchronous: true
                source: root.available && root.artSize >= 28 ? root.player?.artUrl ?? "" : ""
                fillMode: Image.PreserveAspectCrop
                visible: status === Image.Ready
            }
            Row {
                visible: cover.status !== Image.Ready
                anchors.centerIn: parent
                spacing: 4
                height: 30
                Repeater {
                    model: [15, 30, 21, 12]
                    Rectangle {
                        required property int modelData
                        width: 4
                        height: modelData
                        y: (30 - height) / 2
                        radius: 2
                        color: root.ink
                    }
                }
            }
        }
        Label {
            id: track
            visible: root.showTitle
            text: root.title
            font.weight: T1.title.weight
            // Local height budget for artwork and transport controls.
            font.pixelSize: 14
        }
        Label {
            id: byline
            visible: root.showArtist
            text: root.artist
            opacity: .8
            font.pixelSize: T1.caption.size
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Math.max(0, Math.min(7, Math.floor((root.width - 120) / 2)))
            Transport {
                objectName: "compactPrevious"
                direction: -1
                Accessible.name: root.russian ? "Предыдущий трек" : "Previous track"
                enabled: !!root.player?.canGoPrevious
                onClicked: root.player?.Previous()
            }
            Transport {
                objectName: "compactPlayPause"
                direction: 0
                Accessible.name: root.playing ? (root.russian ? "Пауза" : "Pause") : (root.russian ? "Продолжить" : "Play")
                enabled: !!(root.playing ? root.player?.canPause : root.player?.canPlay)
                onClicked: root.player?.PlayPause()
            }
            Transport {
                objectName: "compactNext"
                direction: 1
                Accessible.name: root.russian ? "Следующий трек" : "Next track"
                enabled: !!root.player?.canGoNext
                onClicked: root.player?.Next()
            }
        }
    }

    WheelHandler {
        enabled: root.wheelEnabled && root.available && !!root.player?.canControl
        target: null
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => {
            const ticks = event.angleDelta.y ? event.angleDelta.y / 120 : event.pixelDelta.y / 40
            if (ticks) root.player?.changeVolume(Math.max(-3, Math.min(3, ticks)) * (event.inverted ? -.04 : .04), true)
            event.accepted = !!ticks
        }
    }
}
