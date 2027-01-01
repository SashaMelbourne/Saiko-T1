// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore

// Present the regular dock's shared ToolTipDelegate on the left surface.
// Plasma owns all window streams, media controls, actions and close buttons.
PlasmaCore.ToolTipArea {
    id: preview
    objectName: "sideTaskPreview"

    required property var dock
    required property color ink
    required property Item candidate
    required property bool blocked
    property Item owner: null
    property Item sourceTask: null
    property bool showing: false
    readonly property bool available: !!dock && !!candidate?.running && !!findTask(candidate)
    // Anchor the right edge on the glass. DockPreviews owns the gap.
    x: parent.width + 5
    width: 1
    height: 1
    location: PlasmaCore.Types.LeftEdge
    active: !!sourceTask && !blocked
    interactive: true
    mainItem: sourceTask?.mainItem ?? null
    // Plasma reuses this popup and resets its position mode on each show.
    // Anchor it to the dock even when the sidebar is much wider.
    Binding {
        target: preview.mainItem?.Window.window ?? null
        property: "floating"
        when: preview.showing && target?.visualParent === preview
        value: true
        restoreMode: Binding.RestoreBindingOrValue
    }

    function keys(task: var): string {
        const ids = task?.model?.WinIdList
        return ids?.length ? Array.from(ids, String).sort().join(",") : ""
    }
    function findTask(button: var): var {
        if (!dock || !button?.running) return null
        // Model rows can differ across desktops, activities and pinned apps.
        const key = keys(button)
        return key ? Array.from(dock.taskList?.children ?? []).find(task =>
            task.isWindow && !task.inPopup && task.index >= 0
            && typeof task.updateMainItemBindings === "function" && keys(task) === key) ?? null : null
    }
    function dismiss(): void {
        settle.stop()
        if (showing) hideImmediately()
        owner = null
        sourceTask = null
    }
    function present(button: Item): bool {
        settle.stop()
        const task = findTask(button)
        if (!task || !task.mainItem || blocked) return false
        if (showing && task === sourceTask && owner === button) return true
        dismiss()
        owner = button
        sourceTask = task
        y = Math.round(button.mapToItem(parent, 0, button.height / 2).y)
        showToolTip()
        return true
    }

    onAboutToShow: sourceTask?.updateMainItemBindings()
    onToolTipVisibleChanged: state => showing = state
    onBlockedChanged: {
        if (blocked) dismiss()
        else if (candidate) settle.restart()
    }
    onDockChanged: if (!dock) dismiss()
    onCandidateChanged: {
        settle.stop()
        if (blocked) return
        if (candidate) {
            if (candidate !== owner || !showing) settle.restart()
        } else if (showing) {
            // Plasma keeps interactive tooltips alive while the pointer is
            // crossing the gap or hovering a card.
            hideToolTip()
        }
    }
    Timer {
        id: settle
        // Give the pointer time to cross adjacent icons on its way right.
        interval: preview.showing ? 300 : Kirigami.Units.toolTipDelay
        onTriggered: if (!preview.present(preview.candidate)) preview.dismiss()
    }
    Connections {
        target: preview.dock?.tasksModel ?? null
        enabled: !!preview.sourceTask
        function onRowsAboutToBeRemoved(parent, first, last) {
            const row = preview.sourceTask?.index ?? -1
            if (!parent.valid && row >= first && row <= last) preview.dismiss()
        }
        function onModelAboutToBeReset() { preview.dismiss() }
    }
    onVisibleChanged: if (!visible) dismiss()
    Component.onDestruction: dismiss()
}
