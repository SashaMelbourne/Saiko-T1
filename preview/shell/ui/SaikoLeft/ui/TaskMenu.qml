// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.taskmanager as Tasks

Controls.Menu {
    id: taskPopup

    required property var tasks
    required property var pinModel
    readonly property bool russian: Qt.locale().name.startsWith("ru")
    property var owner: null
    property string identity
    property var entries: []
    popupType: Controls.Popup.Window
    width: Math.min(420, implicitWidth)

    function windowCount(count: int): string {
        return (russian ? "Окон: " : "Windows: ") + count
    }

    function pinAction(url: url): var {
        if (!pinModel || !String(url)) return null
        // launcherPosition also finds pins belonging solely to other activities.
        // Plasma identifies an all-activities pin with the null UUID.
        const scopes = pinModel.launcherActivities(url)
        const globalPin = scopes.includes("00000000-0000-0000-0000-000000000000")
        const local = scopes.length > 0 && !globalPin
        const activity = local ? tasks.activity : ""
        if (local && !activity) return null
        const pinned = globalPin || scopes.includes(activity)
        return {
            action: pinned ? "unpin" : "pin", activity,
            label: local
                ? (pinned ? (russian ? "Открепить в этой комнате" : "Unpin in this activity")
                          : (russian ? "Закрепить в этой комнате" : "Pin in this activity"))
                : (pinned ? (russian ? "Открепить от дока" : "Unpin from dock")
                          : (russian ? "Закрепить в доке" : "Pin to dock")),
            icon: pinned ? "window-unpin-symbolic" : "window-pin-symbolic"
        }
    }

    function changePin(item: var, url: url): void {
        const current = pinAction(url)
        if (!current || item.action !== current.action || item.activity !== current.activity) return
        if (item.activity) {
            if (item.action === "pin") pinModel.requestAddLauncherToActivity(url, item.activity)
            else pinModel.requestRemoveLauncherFromActivity(url, item.activity)
        } else if (item.action === "pin") pinModel.requestAddLauncher(url)
        else pinModel.requestRemoveLauncher(url)
    }

    // Window ids are local to plasmashell on Wayland. Never keep a row number
    // for a deferred action: a window can vanish or move while the menu is up.
    function key(index: var): string {
        if (!index?.valid) return ""
        const ids = tasks.data(index, Tasks.AbstractTasksModel.WinIdList)
        if (ids?.length) return "w:" + Array.from(ids, String).join(",")
        const url = tasks.data(index, Tasks.AbstractTasksModel.LauncherUrlWithoutIcon)
        return url ? "l:" + String(url) : ""
    }

    function showFor(button: var, windowsOnly: bool): void {
        if (!button || button.index < 0) return
        const index = tasks.makeModelIndex(button.index)
        identity = key(index)
        if (!identity) return
        const items = []
        if (button.grouped) {
            for (let n = 0; n < button.childCount; ++n) {
                const child = tasks.makeModelIndex(button.index, n)
                const id = key(child)
                if (id) items.push({ action: "window", id,
                    label: tasks.data(child, Qt.DisplayRole) || button.Accessible.name,
                    icon: tasks.data(child, Tasks.AbstractTasksModel.IsActive) ? "dialog-ok" : "window" })
            }
        }
        if (!windowsOnly) {
            const m = button.model
            if (m.CanLaunchNewInstance || m.IsLauncher)
                items.push({ action: "new", label: russian ? "Новое окно" : "New window", icon: "window-new" })
            const pin = pinAction(m.LauncherUrlWithoutIcon)
            if (pin) items.push(pin)
            if (!button.grouped && m.IsWindow && m.IsClosable)
                items.push({ action: "close", label: russian ? "Закрыть окно" : "Close window", icon: "window-close" })
        }
        if (!items.length) return
        owner = button
        entries = items
        // implicitHeight can still refer to the previous menu until polish.
        const center = button.mapToItem(parent.parent, 0, button.height / 2).y
        let total = topPadding + bottomPadding + Math.max(0, count - 1) * spacing
        for (let i = 0; i < count; ++i) total += itemAt(i).implicitHeight
        // Wayland commits the first window size before ListView polish.
        // Use the same measured rows for both the anchor and the popup.
        const extent = Math.min(total, Math.max(1, button.Window.window.height - 16))
        parent.y = Math.round(center - extent / 2) - 1
        height = extent
        popup(parent, 0, 0)
    }

    function perform(item: var): void {
        if (!owner || owner.index < 0) return
        const current = tasks.makeModelIndex(owner.index)
        if (key(current) !== identity) return
        const m = owner.model
        if (item.action === "window") {
            for (let n = 0; n < owner.childCount; ++n) {
                const child = tasks.makeModelIndex(owner.index, n)
                if (key(child) === item.id) {
                    tasks.requestActivate(child)
                    return
                }
            }
        } else if (item.action === "close") {
            if (!owner.grouped && m.IsWindow && m.IsClosable) tasks.requestClose(current)
        } else if (item.action === "new") {
            if (m.CanLaunchNewInstance || m.IsLauncher) tasks.requestNewInstance(current)
        } else {
            changePin(item, m.LauncherUrlWithoutIcon)
        }
    }

    Connections {
        target: taskPopup.tasks
        enabled: taskPopup.visible
        function onRowsAboutToBeRemoved() { taskPopup.close() }
        function onRowsAboutToBeMoved() { taskPopup.close() }
        function onRowsAboutToBeInserted() { taskPopup.close() }
        function onModelAboutToBeReset() { taskPopup.close() }
        function onLayoutAboutToBeChanged() { taskPopup.close() }
    }

    Instantiator {
        model: taskPopup.entries
        delegate: Controls.MenuItem {
            required property var modelData
            text: modelData.label
            icon.name: modelData.icon
            onTriggered: taskPopup.perform(modelData)
        }
        onObjectAdded: (index, item) => taskPopup.insertItem(index, item)
        onObjectRemoved: (index, item) => taskPopup.removeItem(item)
    }
}
