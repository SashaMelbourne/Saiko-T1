// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import "MaterialInk.js" as MaterialInk

// Keep the full input target and glyph geometry fixed in every state.
T.AbstractButton {
    id: button
    required property color ink
    required property int fade
    property bool primary: false
    property bool regularActive: false
    property bool materialLight: false
    implicitHeight: 40
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    Keys.onPressed: event => {
        if (event.key !== Qt.Key_Return && event.key !== Qt.Key_Enter) return
        event.accepted = true
        if (!event.isAutoRepeat) button.click()
    }
    background: Rectangle {
        radius: 10
        color: MaterialInk.selection(button.materialLight,button.regularActive,button.ink)
        opacity: feedback.value
        ButtonFade {
            id: feedback
            duration: button.visible ? button.fade : 0
            level: !button.enabled ? 0 : button.down ? .22 : button.visualFocus ? .16
                : button.hovered ? (button.primary ? .14 : .10) : button.primary ? .08 : 0
        }
    }
}
