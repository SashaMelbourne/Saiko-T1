// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import org.kde.plasma.workspace.keyboardlayout as Keyboard

Item {
    readonly property bool supported: Keyboard.KWinVirtualKeyboard.available
    readonly property bool opened: Keyboard.KWinVirtualKeyboard.visible
    readonly property real panelHeight: Qt.inputMethod.keyboardRectangle.height
    function present() { Keyboard.KWinVirtualKeyboard.forceActivate() }
    function dismiss() { Keyboard.KWinVirtualKeyboard.active = false }
}
