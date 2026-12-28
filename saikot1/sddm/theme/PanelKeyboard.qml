// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.VirtualKeyboard

InputPanel {
    property bool requested: false
    readonly property bool supported: true
    readonly property bool opened: requested && Qt.inputMethod.visible
    readonly property real panelHeight: height
    visible: requested
    active: opened
    function present() { requested = true; Qt.inputMethod.show() }
    function dismiss() { requested = false; Qt.inputMethod.hide() }
    Connections {
        target: Qt.inputMethod
        function onVisibleChanged() { if (!Qt.inputMethod.visible) requested = false }
    }
}
