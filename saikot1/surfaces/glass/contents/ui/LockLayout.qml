// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtCore
import QtQuick.Layouts
import QtQuick.Effects
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.plasma.clock as PlasmaClock
import org.kde.plasma.extras as Extras
import org.kde.plasma.workspace.components as PW
import org.kde.breeze.components as Breeze

// All bindings below are scoped to this instance. Removing the wallpaper,
// switching user or losing the supported geometry restores Breeze.
Item {
    id: layout
    required property var host
    required property var page
    required property var column
    required property var body
    required property var fields
    required property var entry
    required property var actions
    readonly property var field: entry?.children.find(c => c instanceof Extras.PasswordField) ?? null
    readonly property var submit: entry?.children.find(c => c instanceof T.Button) ?? null
    readonly property var playback: fields?.children.find(c => c instanceof Loader) ?? null
    readonly property var user: page?.userListCurrentItem ?? null
    readonly property var nameLabel: user?.children.find(c => c instanceof T.Label) ?? null
    readonly property var notice: column?.children.find(c => c instanceof T.Label) ?? null
    readonly property var footer: host?.footer
    readonly property var clock: host?.clock
    // Breeze's fader inherits a dark scope even when Saiko T1 is light.
    // Read the same window palette as the wallpaper and the digit shader.
    readonly property bool light: Kirigami.Theme.backgroundColor.hslLightness > .5
    readonly property int w: host?.width ?? 0
    readonly property int h: host?.height ?? 0
    readonly property int unit: Math.max(13, Kirigami.Theme.defaultFont.pixelSize)
    readonly property int face: Math.round(Math.min(66, h * .076))
    readonly property int userHeight: face + 9 + Math.max(22, nameLabel?.implicitHeight ?? 0)
    readonly property int base: Math.min(Math.round(h * .83),
        h - Math.max(118, fields?.implicitHeight + 50 + (page?.authenticationTypeItem?.implicitHeight ?? 0)
                     + (notice?.implicitHeight ?? 0)))
    readonly property int offset: base - Math.round((page?.height ?? 0) * .5)
    readonly property real fade: host?.mainStack?.opacity ?? 0

    // Sum position properties explicitly so layout and keyboard changes update
    // the decoration in the very same frame as the real controls.
    function at(item) {
        let x = 0, y = 0
        for (let p = item; p && p !== host?.parent; p = p.parent) {
            x += p.x
            y += p.y
        }
        return Qt.point(x, y)
    }

    parent: host
    anchors.fill: parent
    z: 1
    enabled: false
    Accessible.ignored: true

    // Reuse the greeter's wallpaper texture. Keep detail and colour when the
    // native full-screen blur would blow out light backgrounds.
    ShaderEffectSource {
        id: wallpaperTexture
        anchors.fill: parent
        sourceItem: layout.host?.source ?? null
        live: true
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: layout.light ? "#99000000" : "#63000000" }
            GradientStop { position: .25; color: layout.light ? "#8a000000" : "#37000000" }
            GradientStop { position: .40; color: layout.light ? "#78000000" : "#1c000000" }
            GradientStop { position: .50; color: layout.light ? "#73000000" : "#2a000000" }
            GradientStop { position: .59; color: layout.light ? "#76000000" : "#36000000" }
            GradientStop { position: .78; color: Qt.alpha("black", layout.light ? .48 + .07 * layout.fade : .25 + .16 * layout.fade) }
            GradientStop { position: 1; color: Qt.alpha("black", layout.light ? .51 + .15 * layout.fade : .29 + .21 * layout.fade) }
        }
    }

    // Use the time, format and visibility of the system clock. Place the
    // localised short calendar line first and keep all digits tabular.
    Binding { target: layout.clock; property: "scale"; value: 0 }
    Binding { target: layout.clock?.shadow ?? null; property: "visible"; value: false }
    PlasmaClock.Clock { id: calendar; trackSeconds: false }
    GlassProfile {
        id: optics
        location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/saiko-t1/glass.ini"
        category: "Clock"
    }
    Column {
        visible: !!layout.clock?.visible
        opacity: layout.clock?.opacity ?? 0
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.round(layout.h * .084)
        spacing: -Math.round(digits.font.pixelSize * .15)
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowBlur: .72
            shadowOpacity: .18
            shadowVerticalOffset: 3
        }
        ClockDate {
            anchors.horizontalCenter: parent.horizontalCenter
            day: calendar.dateTime
            screenHeight: layout.h
        }
        GlassClock {
            id: digits
            anchors.horizontalCenter: parent.horizontalCenter
            surface: layout
            wallpaper: wallpaperTexture
            rawWallpaper: true
            optical: optics.optical
            density: optics.density
            depth: optics.depth
            bend: optics.bend
            frost: optics.frost
            saturation: optics.saturation
            reflections: optics.reflections
            glint: optics.glint
            text: layout.clock?.children[0]?.text ?? ""
            color: "#e9ffffff"
            digitSize: Math.round(Math.min(170, layout.h * .169, layout.w * .154))
            font.weight: 610
            font.variableAxes: ({ "wght": 595 })
            font.features: ({ "tnum": 1 })
            renderType: Text.NativeRendering
        }
    }

    // Move the existing user and form as a pair, leaving room for error
    // messages, additional authentication methods and accessibility hints.
    Binding { target: layout.page?.userList?.anchors ?? null; property: "bottomMargin"; value: -layout.offset }
    Binding { target: layout.page?.userList ?? null; property: "implicitHeight"; value: layout.userHeight }
    Binding { target: layout.user; property: "faceSize"; value: layout.face }
    Binding { target: layout.user; property: "height"; value: layout.userHeight }
    Binding { target: layout.nameLabel?.anchors ?? null; property: "topMargin"; value: 7 }
    Binding { target: layout.nameLabel; property: "font.pointSize"; value: Kirigami.Theme.defaultFont.pointSize + 2 }
    Binding { target: layout.nameLabel; property: "font.weight"; value: Font.DemiBold }
    Binding { target: layout.nameLabel; property: "color"; value: "white" }

    // With no profile photo show initials instead of the generic avatar.
    readonly property bool initials: !!user && !user.avatarPath
    Binding { target: layout.user?.children.find(c => c instanceof ShaderEffect) ?? null; property: "opacity"; value: 0; when: layout.initials }
    Binding { target: layout.user?.children.find(c => c instanceof Rectangle) ?? null; property: "opacity"; value: 0; when: layout.initials }
    LockLens {
        settings: optics
        wallpaper: wallpaperTexture
        origin: Qt.point(x, y)
        emphasis: 1
        visible: layout.initials && !!layout.page?.userList?.visible
        opacity: layout.fade
        anchors.horizontalCenter: parent.horizontalCenter
        y: layout.at(layout.page?.userList).y
        width: layout.face
        height: width
        radius: width/2
        Text {
            anchors.centerIn: parent
            text: (layout.user?.name ?? "").trim().split(/\s+/).slice(0, 2).map(s => Array.from(s)[0]).join("").toLocaleUpperCase()
            font.pixelSize: Math.round(layout.face * (text.length > 1 ? .36 : .44))
            font.weight: Font.DemiBold
            color: "white"
            textFormat: Text.PlainText
        }
    }

    Binding { target: layout.column?.anchors ?? null; property: "topMargin"; value: layout.offset + 10 }
    Binding { target: layout.column; property: "spacing"; value: 0 }
    Binding { target: layout.column?.children[0]?.Layout ?? null; property: "topMargin"; value: 0 }
    Binding { target: layout.notice; property: "visible"; value: !!layout.notice?.text }
    Binding { target: layout.notice; property: "color"; value: "white" }
    Binding { target: layout.notice; property: "bottomPadding"; value: layout.notice?.contentHeight > 0 ? 6 : 0 }
    Binding { target: layout.notice; property: "font.italic"; value: false }
    Binding { target: layout.notice; property: "font.pointSize"; value: Kirigami.Theme.defaultFont.pointSize }
    Binding { target: layout.body?.Layout ?? null; property: "maximumHeight"; value: layout.body?.implicitHeight ?? 0 }
    Binding { target: layout.fields; property: "spacing"; value: 8 }
    Repeater {
        model: layout.fields?.children.filter(c => c instanceof T.Label) ?? []
        delegate: Item {
            id: tip
            required property var modelData
            Binding { target: tip.modelData; property: "color"; value: "#f0ffffff" }
            Binding { target: tip.modelData; property: "font.pixelSize"; value: Math.max(11, layout.unit - 2) }
            Binding { target: tip.modelData; property: "wrapMode"; value: Text.WordWrap }
        }
    }

    // Draw one continuous lens. The eye, cursor, text, focus handling and
    // submit control still belong to Plasma.
    Binding { target: layout.entry; property: "spacing"; value: 1 }
    Binding { target: layout.entry?.Layout ?? null; property: "maximumWidth"; value: Math.max(222, layout.unit * 17) }
    Binding { target: layout.entry?.Layout ?? null; property: "alignment"; value: Qt.AlignHCenter }
    Binding { target: layout.field?.background ?? null; property: "opacity"; value: 0 }
    Binding { target: layout.submit?.background ?? null; property: "opacity"; value: 0 }
    Binding { target: layout.field; property: "color"; value: "white" }
    Binding { target: layout.field; property: "placeholderTextColor"; value: "#e5ffffff" }
    Binding { target: layout.field; property: "leftPadding"; value: 13 }
    Binding { target: layout.field; property: "font.pointSize"; value: Kirigami.Theme.defaultFont.pointSize + 1 }

    // Keep Breeze's actual controls, accessibility and handlers. Only replace
    // their artwork when this version of KDE uses a known action name.
    component SessionMark: LoginGlyph {
        id: mark
        required property var button
        parent: button
        anchors.centerIn: parent
        enabled: false
        Accessible.ignored: true
        glyph: {
            const name = button?.icon.name ?? ""
            switch (name) {
            case "system-suspend-hibernate": return "system-hibernate"
            case "system-switch-user": return "system-user-list"
            case "input-keyboard-virtual-off": return "input-keyboard-virtual-show"
            case "input-keyboard-virtual-on": return "input-keyboard-virtual-hide"
            default: return name
            }
        }
        Binding {
            target: mark.button?.contentItem ?? null
            property: "opacity"
            when: !!mark.button?.contentItem && mark.drawing.length > 0
            value: 0
        }
    }

    SessionMark { button: layout.submit; side: 20 }
    Repeater {
        model: (layout.field?.children ?? []).filter(c => c instanceof RowLayout)
        delegate: Repeater {
            required property var modelData
            model: modelData.children.filter(c => c instanceof T.ToolButton)
            delegate: Item {
                id: eye
                required property var modelData
                SessionMark { button: eye.modelData; side: 19 }
            }
        }
    }
    LockLens {
        settings: optics
        id: capsule
        wallpaper: wallpaperTexture
        origin: Qt.point(x, y)
        readonly property point pos: layout.at(layout.entry)
        visible: !!layout.entry?.visible
        opacity: layout.fade
        x: pos.x - 3
        y: pos.y - 3
        width: (layout.entry?.width ?? 0) + 6
        height: (layout.entry?.height ?? 0) + 6
        radius: height / 2
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: Qt.alpha("white", layout.field?.activeFocus ? .075 : 0)
        }
        LockLens {
            readonly property var btn: layout.submit
            settings: optics
            wallpaper: wallpaperTexture
            origin: Qt.point(capsule.x + x, capsule.y + y)
            visible: !!btn?.visible
            x: (btn?.x ?? 0) + 5
            anchors.verticalCenter: parent.verticalCenter
            width: parent.height - 10
            height: width
            radius: width / 2
            emphasis: btn?.down ? 1 : btn?.hovered || btn?.activeFocus ? .78 : .4
            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: Qt.alpha("white", parent.emphasis * .27)
            }
        }
    }

    // The top-right utility area retains the keyboard picker and battery.
    Binding { target: layout.footer?.anchors ?? null; property: "bottomMargin"; value: layout.h - 18 - (layout.footer?.height ?? 0) }
    Binding { target: layout.footer?.anchors ?? null; property: "leftMargin"; value: Math.max(0, layout.w - (layout.footer?.implicitWidth ?? 0) - 28) }
    Binding { target: layout.footer?.anchors ?? null; property: "rightMargin"; value: 28 }
    Binding { target: layout.footer; property: "spacing"; value: 8 }
    Repeater {
        model: layout.footer?.children.filter(c => c instanceof T.ToolButton) ?? []
        delegate: Item {
            id: utility
            required property var modelData
            required property int index
            readonly property var switcher: modelData.children.find(c => c instanceof PW.KeyboardLayoutSwitcher) ?? null
            readonly property bool hasCode: !!switcher?.layoutNames?.shortName
            readonly property var label: modelData?.contentItem?.children[0]?.children[1] ?? null
            Binding {
                target: utility.label
                property: "text"
                when: utility.hasCode
                value: utility.switcher?.layoutNames?.shortName?.toUpperCase() ?? ""
            }
            Binding { target: utility.modelData; property: "display"; value: utility.hasCode ? T.Button.TextOnly : T.Button.IconOnly }
            Binding { target: utility.modelData; property: "font.pointSize"; value: Kirigami.Theme.defaultFont.pointSize }
            Binding { target: utility.modelData?.background ?? null; property: "opacity"; value: 0 }
            LockLens {
                settings: optics
                readonly property point pos: layout.at(utility.modelData)
                x: pos.x
                y: pos.y
                width: utility.modelData.width
                height: utility.modelData.height
                visible: utility.modelData.visible
                opacity: layout.footer?.opacity ?? 0
                emphasis: utility.modelData.hovered || utility.modelData.activeFocus ? .72 : .12
                wallpaper: wallpaperTexture
                origin: pos
            }
            SessionMark { button: utility.hasCode ? null : utility.modelData; side: 21 }
            Binding { target: utility.label; property: "color"; value: "white" }
        }
    }

    readonly property var battery: footer?.children.find(c => c instanceof Breeze.Battery) ?? null
    Binding { target: layout.battery?.children.find(c => c instanceof T.Label) ?? null; property: "color"; value: "white" }

    // Power actions stay separate from sign-in. Their original shortcuts,
    // visibility checks, accessible names and hover states are retained.
    Binding { target: layout.actions?.parent ?? null; property: "implicitHeight"; value: 0 }
    Binding { target: layout.actions?.anchors ?? null; property: "horizontalCenterOffset"; value: Math.round((layout.w - (layout.actions?.width ?? 0))/2) - 28 }
    Binding { target: layout.actions?.anchors ?? null; property: "verticalCenterOffset"; value: Math.round(layout.h - layout.at(layout.actions?.parent).y - (layout.actions?.height ?? 0)/2) - 28 }
    Binding { target: layout.actions; property: "columnSpacing"; value: 6 }
    Repeater {
        model: layout.actions?.children ?? []
        delegate: Item {
            id: action
            required property var modelData
            readonly property var btn: modelData
            readonly property point pos: layout.at(btn)
            visible: !!btn?.visible
            opacity: layout.fade
            x: pos.x
            y: pos.y
            width: btn?.width ?? 0
            height: btn?.height ?? 0
            SessionMark { button: action.btn }
            Binding { target: action.btn; property: "icon.width"; value: 22 }
            Binding { target: action.btn; property: "icon.height"; value: 22 }
            Binding { target: action.btn; property: "padding"; value: 8 }
            Binding { target: action.btn; property: "leftInset"; value: 0 }
            Binding { target: action.btn; property: "implicitWidth"; value: 38 }
            Binding { target: action.btn; property: "implicitHeight"; value: 38 }
            Binding { target: action.btn?.contentItem?.children[0] ?? null; property: "color"; value: "white" }
            Binding { target: action.btn?.contentItem?.children[1] ?? null; property: "opacity"; value: 0 }
            LockLens {
                settings: optics
                anchors.fill: parent
                wallpaper: wallpaperTexture
                origin: action.pos
                Rectangle {
                    anchors.fill: parent
                    radius: width/2
                    color: Qt.alpha("white", action.btn?.activeFocus ? .12 : 0)
                }
            }
            Rectangle {
                visible: action.btn?.hovered || action.btn?.activeFocus
                anchors.bottom: parent.top
                anchors.bottomMargin: 8
                x: Math.min((parent.width - width)/2, layout.w - parent.x - width - 12)
                width: title.width + 22
                height: title.height + 12
                radius: height/2
                color: "#bc252527"
                Text {
                    id: title
                    anchors.centerIn: parent
                    text: action.btn?.text.replace(/&/g, "") ?? ""
                    font.pixelSize: layout.unit
                    color: "white"
                }
            }
        }
    }
    Binding { target: layout.playback?.Layout ?? null; property: "preferredHeight"; value: 0 }
    Loader {
        id: media
        active: !!layout.playback?.item
        sourceComponent: LockPlayer {
            settings: optics
            host: layout.host
            player: layout.playback?.item ?? null
            wallpaper: wallpaperTexture
        }
    }
}
