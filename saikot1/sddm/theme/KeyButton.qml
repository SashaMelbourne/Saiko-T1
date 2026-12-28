// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls.Basic as C

C.AbstractButton {
    id: control
    required property Item surface
    required property string glyph
    required property string label
    property bool subtle: false
    implicitWidth: 42
    implicitHeight: implicitWidth
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: label
    C.ToolTip.visible: hovered && label.length > 0
    C.ToolTip.delay: 750
    C.ToolTip.text: label
    background: FormGlass {
        surface: control.surface
        focused: control.visualFocus
        emphasis: control.down ? 1 : control.hovered || focused ? .72 : .17
        opacity: !control.subtle || control.hovered || focused ? 1 : 0
    }
    contentItem: LoginGlyph {
        glyph: control.glyph
        side: Math.min(22, Math.round(control.width * .55))
    }
}
