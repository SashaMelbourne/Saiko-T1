// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtCore
import QtQuick.Templates as T

LoginBackdrop {
    id: scene
    required property Item users
    required property Item controls
    readonly property string directory: StandardPaths.writableLocation(StandardPaths.RuntimeLocation) + "/saikot1-login/"
    photoUrl: directory + "wall.ppm"
    profileUrl: directory + "visual.ini"
    readonly property int fade: Math.round(1.6 * speed)
    readonly property LoginDeparture departure: LoginDeparture {
        viewportHeight: scene.height
        motion: scene.moving ? scene.speed : 0
    }
    exitOffset: departure.clockY
    exitAlpha: departure.formAlpha
    exitShade: departure.shadeAlpha
    pendingAlpha: departure.pendingAlpha

    // Keep Breeze's user selection and all personal photographs. Give its
    // generic placeholder a frosted initial without the white profile ring.
    Repeater {
        model: (scene.users?.contentItem?.children ?? []).filter(u =>
            u.avatarPath === "qrc:/qt/qml/org/kde/plasma/login/.face.icon" && !!u.name)
        delegate: Item {
            id: initial
            required property var modelData
            readonly property var avatar: modelData.children.find(c => c instanceof ShaderEffect && "colorBorder" in c)
            readonly property var image: avatar?.source?.sourceItem
            Binding { target: initial.avatar ?? null; property: "opacity"; value: 0 }
            Binding { target: initial.image ?? null; property: "opacity"; value: 0 }
            FormGlass {
                parent: initial.modelData
                surface: scene
                visible: !!initial.avatar && !!initial.image
                width: initial.avatar?.width ?? 0
                height: width
                anchors.horizontalCenter: parent.horizontalCenter
                emphasis: parent.isCurrent ? .64 : .1
                // The username prompt has an instruction as its display
                // name and no account. Never turn that copy into initials.
                LoginGlyph {
                    anchors.centerIn: parent
                    visible: !initial.modelData.userName
                    glyph: "user-identity"
                    side: Math.round(parent.width * .48)
                }
                Text {
                    anchors.centerIn: parent
                    visible: !!initial.modelData.userName
                    text: Array.from(initial.modelData.name.trim())[0]?.toLocaleUpperCase() ?? ""
                    textFormat: Text.PlainText
                    color: "white"
                    font.pixelSize: Math.max(1,parent.width * .42)
                    font.weight: Font.Medium
                }
            }
        }
    }
    Repeater {
        model: (scene.controls?.children ?? []).filter(item => item instanceof T.ToolButton)
        delegate: Item {
            id: utility
            required property var modelData
            // The desktop keyboard switcher exposes a localized long name
            // for accessibility and a short code suitable for a glass disc.
            readonly property var layoutNames: modelData.children.find(c => "layoutNames" in c)?.layoutNames
            readonly property string layoutCode: (layoutNames?.shortName || layoutNames?.displayName || "").toLocaleUpperCase()
            Binding {
                target: utility.modelData
                property: "contentItem"
                value: LoginGlyph {
                    glyph: utility.modelData.icon.name
                    visible: !utility.layoutCode
                    side: 21
                }
            }
            Binding { target: utility.modelData; property: "background"; value: disk }
            FormGlass {
                id: disk
                surface: scene
                implicitWidth: 38
                implicitHeight: 38
                focused: utility.modelData.visualFocus
                emphasis: utility.modelData.hovered ? .8 : .12
                Text {
                    anchors.centerIn: parent
                    width: parent.width - 10
                    color: "white"
                    visible: text.length > 0
                    text: utility.layoutCode
                    textFormat: Text.PlainText
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    minimumPixelSize: 10
                    fontSizeMode: Text.HorizontalFit
                    elide: Text.ElideRight
                }
            }
        }
    }
}
