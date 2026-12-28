// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.breeze.components as Breeze
import org.kde.plasma.extras as Extras

// Only opt in on the single-user Breeze greeter we recognise. Nothing here
// handles events, connects to the authenticator or reads text from an editor.
Item {
    id: skin
    enabled: false
    Accessible.ignored: true
    function wallpaperLayer(item, depth) {
        if (!item || depth < 0 || item === skin) return null
        if (item instanceof Breeze.WallpaperFader) return item
        for (const child of item.children) {
            const found = wallpaperLayer(child, depth - 1)
            if (found) return found
        }
        return null
    }
    readonly property var host: Qt.application.name === "kscreenlocker_greet"
        ? wallpaperLayer(Window.window?.contentItem, 4) : null
    readonly property real loginProgress: host?.factor ?? 0
    readonly property var page: host?.mainStack?.currentItem ?? null
    readonly property var column: page?.children.find(c => c instanceof ColumnLayout) ?? null
    readonly property var body: column?.children.find(c => c instanceof ColumnLayout) ?? null
    readonly property var fields: body?.children.find(c => c instanceof ColumnLayout) ?? null
    readonly property var row: fields?.children.find(c => c instanceof RowLayout
        && c.children.some(b => b instanceof Extras.PasswordField)) ?? null
    readonly property var actions: page instanceof Breeze.SessionManagementScreen
        ? page.actionItems[0]?.parent ?? null : null
    readonly property bool compatible: page instanceof Breeze.SessionManagementScreen
        && host.clock instanceof Breeze.Clock && host.footer instanceof RowLayout
        && page.userList?.count === 1 && row && actions instanceof GridLayout
        && column?.children.length === 5 && row.children.some(c => c instanceof T.Button)
        && host.width >= 720 && host.height >= 480 && GraphicsInfo.api !== GraphicsInfo.Software
    Loader {
        active: skin.compatible
        sourceComponent: LockLayout {
            host: skin.host
            page: skin.page
            column: skin.column
            body: skin.body
            fields: skin.fields
            entry: skin.row
            actions: skin.actions
        }
    }
}
