// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls.Basic as C
import "SaikoButtonTokens.js" as Tokens

Rectangle {
    id: skin
    required property C.AbstractButton control
    required property bool light
    required property int shortDuration
    property string role: "secondary"
    property bool solid: false
    readonly property string effectiveRole: !control.enabled ? "disabled"
        : control.checked ? "selected" : role
    readonly property var paletteEntry: (light ? Tokens.data.light : Tokens.data.dark)[effectiveRole]
    readonly property color foreground: Qt.alpha(paletteEntry.ink, paletteEntry.inkAlpha ?? 1)
    readonly property color base: light ? Tokens.data.window.light : Tokens.data.window.dark
    readonly property color tintColor: paletteEntry.paint
    readonly property int feedback: Math.max(0, Math.round(shortDuration * Tokens.data.feedback / 100))
    property int phase: !control.enabled ? 0 : control.down ? 2 : control.hovered ? 1 : 0
    readonly property real targetAlpha: paletteEntry.alpha[phase]
    property bool focusVisible: control.enabled && control.visualFocus
    property real strength: 0
    property bool ready: false
    function settle() {
        fade.stop()
        strength = targetAlpha
    }
    Component.onCompleted: {
        settle()
        ready = true
    }
    onFeedbackChanged: if (ready && !feedback) settle()
    onPaletteEntryChanged: if (ready) settle()
    onTargetAlphaChanged: {
        if (ready) {
            fade.stop()
            if (feedback && control.enabled) {
                fade.to = targetAlpha
                fade.start()
            } else settle()
        }
    }
    NumberAnimation {
        id: fade
        target: skin
        property: "strength"
        duration: skin.feedback
        easing.type: Easing.OutCubic
    }
    color: solid ? Qt.rgba(base.r * (1-strength) + tintColor.r * strength,
                           base.g * (1-strength) + tintColor.g * strength,
                           base.b * (1-strength) + tintColor.b * strength, 1)
                 : Qt.alpha(tintColor, strength)
    Rectangle {
        visible: skin.focusVisible
        anchors.fill: parent
        anchors.margins: Tokens.data.focus.inset
        radius: Math.max(0, skin.radius - anchors.margins)
        color: "transparent"
        border.width: Tokens.data.focus.width
        border.color: skin.foreground
    }
}
