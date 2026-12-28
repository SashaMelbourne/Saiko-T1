// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.kwin as KWin

// Keep window activation, stacking order and keyboard ownership in KWin.
// A short strip survives narrow and portrait screens without scaling text.
KWin.TabBoxSwitcher {
    id: switcher
    Instantiator {
        active: switcher.visible
        delegate: PlasmaCore.Dialog {
            id: bubble
            location: PlasmaCore.Types.Floating
            flags: Qt.ToolTip | Qt.X11BypassWindowManagerHint
            visible: switcher.visible
            x: Math.round(switcher.screenGeometry.x + (switcher.screenGeometry.width - width) / 2)
            y: Math.round(switcher.screenGeometry.y + (switcher.screenGeometry.height - height) / 2)

            mainItem: FocusScope {
                id: surface
                focus: true
                readonly property int cap: Math.max(108, Math.floor(switcher.screenGeometry.width * 0.88) - 32)
                readonly property int columns: Math.max(1, Math.min(7, Math.floor(cap / 168)))
                readonly property int cell: Math.min(218, Math.floor(cap / columns))
                readonly property int time: Math.min(150, Kirigami.Units.shortDuration)
                readonly property int picture: Math.min(Math.round(cell * 0.55), Math.floor(switcher.screenGeometry.height * 0.45))
                readonly property color ink: Kirigami.Theme.textColor
                readonly property bool dark: ink.hslLightness > 0.5
                width: Math.max(1, Math.min(columns, strip.count)) * cell + 4
                height: picture + titleMetrics.height + 72
                opacity: 0
                Component.onCompleted: enter.start()
                NumberAnimation {
                    id: enter
                    target: surface
                    property: "opacity"
                    from: 0
                    to: 1
                    duration: surface.time
                    easing.type: Easing.OutCubic
                }
                FontMetrics { id: titleMetrics; font: Kirigami.Theme.defaultFont }

                ListView {
                    id: strip
                    anchors.fill: parent
                    anchors.margins: 2
                    focus: true
                    clip: true
                    orientation: ListView.Horizontal
                    boundsBehavior: Flickable.StopAtBounds
                    model: switcher.model
                    currentIndex: switcher.currentIndex
                    keyNavigationEnabled: false
                    highlightMoveDuration: surface.time
                    highlightMoveVelocity: -1
                    highlightResizeDuration: 0
                    highlight: Item {
                        width: surface.cell
                        height: strip.height
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 2
                            radius: 12
                            color: surface.dark ? Qt.rgba(1,1,1,0.06) : Qt.rgba(0,0,0,0.06)
                        }
                    }
                    delegate: MouseArea {
                        id: tile
                        width: surface.cell
                        height: strip.height
                        hoverEnabled: true
                        Accessible.name: model.caption
                        Accessible.role: Accessible.ListItem
                        Accessible.onPressAction: switcher.model.activate(index)
                        onClicked: switcher.model.activate(index)

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 2
                            radius: 12
                            color: surface.dark ? Qt.rgba(1,1,1,0.035) : Qt.rgba(0,0,0,0.035)
                            opacity: tile.containsMouse && !tile.ListView.isCurrentItem ? 1 : 0
                            Behavior on opacity { NumberAnimation { duration: surface.time } }
                        }
                        Item {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 12
                            width: parent.width - 26
                            height: surface.picture
                            KWin.WindowThumbnail {
                                anchors.fill: parent
                                wId: model.windowId
                            }
                            Kirigami.Icon {
                                width: 40
                                height: width
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.verticalCenter: parent.bottom
                                anchors.verticalCenterOffset: 20
                                source: model.icon
                                scale: tile.ListView.isCurrentItem ? 1 : 0.91
                                Behavior on scale {
                                    NumberAnimation { duration: surface.time; easing.type: Easing.OutCubic }
                                }
                            }
                        }
                        Text {
                            width: parent.width - 24
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 10
                            color: surface.ink
                            font: Kirigami.Theme.defaultFont
                            text: model.caption
                            textFormat: Text.PlainText
                            horizontalAlignment: Text.AlignHCenter
                            maximumLineCount: 1
                            elide: Text.ElideRight
                            opacity: tile.ListView.isCurrentItem ? 1 : 0.76
                        }
                    }
                }
                function move(step) {
                    if (strip.count)
                        switcher.currentIndex = (switcher.currentIndex + strip.count + step) % strip.count
                }
                Keys.onPressed: event => {
                    const rtl = Qt.application.layoutDirection === Qt.RightToLeft
                    switch (event.key) {
                    case Qt.Key_Left: move(rtl ? 1 : -1); break
                    case Qt.Key_Right: move(rtl ? -1 : 1); break
                    case Qt.Key_Up: move(-1); break
                    case Qt.Key_Down: move(1); break
                    default: return
                    }
                    event.accepted = true
                }
            }
            onSceneGraphError: () => {}
        }
    }
}
