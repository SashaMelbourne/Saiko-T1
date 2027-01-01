// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import "Native" as Native

Native.PanelController {
    uiDirectory: Qt.resolvedUrl("ui/")
    Component.onDestruction: releasePanels()
}
