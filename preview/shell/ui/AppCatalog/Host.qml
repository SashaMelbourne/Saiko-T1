// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: host
    property var owner: null
    readonly property bool menuVisible: menu.coversDock
    function toggle(): void { menu.toggle() }
    CatalogWindow {
        id: menu
        launcher: host.owner?.catalogApplet ?? null
        sourceButton: host.owner?.sideLauncher ?? null
        prefs: host.owner?.catalogPrefs ?? null
        fontMode: host.owner?.catalogPrefs?.uiFontMode ?? "sans"
    }
}
