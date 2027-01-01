// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "ActionIcon.js" as ActionIcon
import QtQuick.Controls as Controls
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.taskmanager as Tasks

Item {
    id: root

    property var pins: []
    property color ink: palette.windowText
    property color accent: palette.highlight
    property bool light: false
    property bool brightActions: false
    // Allow only the registered KDE launchers, never infer from a window title.
    function brightName(item: var): string {
        if (!brightActions || !item) return ""
        const icon = item.decoration
        const name = typeof icon === "string" ? icon : icon?.name
        const id = String(name || item.AppId || item.LauncherUrlWithoutIcon || "")
            .replace(/^applications:/, "").replace(/\.desktop$/, "")
        if (id === "org.kde.dolphin" || id === "dolphin") return "org.kde.dolphin"
        if (id === "org.kde.konsole" || id === "konsole" || id === "utilities-terminal")
            return "utilities-terminal"
        return ""
    }
    readonly property DockInk dockInk: DockInk { active: root.light }
    property bool wheelEnabled: true
    property real motion: 100
    // At KDE's zero duration setting longDuration still reports 1 ms.
    readonly property bool animate: motion > 0 && Kirigami.Units.shortDuration > 0
    property real maxGridHeight: 550
    readonly property int count: tasks.count
    readonly property int rowHeight: Math.max(48, Math.min(68, Math.round(width / 3)))
    readonly property int iconSize: Math.min(50, Math.round(width * .24), rowHeight - 16)

    implicitHeight: Math.max(0, Math.min(maxGridHeight, Math.ceil(count / 3) * rowHeight))

    // KWin needs the actual Quick item on this layer surface as well as a
    // global rectangle. Coalesce layout and model changes from the same turn.
    function scheduleGeometry(): void {
        Qt.callLater(root.publishGeometry)
    }

    function publishGeometry(): void {
        if (!visible || !Window.window?.visible || grid.width <= 0 || grid.height <= 0) return
        grid.forceLayout()
        for (let row = 0; row < tasks.count; ++row)
            publishTask(row, grid.itemAtIndex(row))
    }

    function publishTask(row: int, delegate: var): void {
        if (delegate && !delegate.running) return
        const index = grid.model.makeModelIndex(row)
        if (!index.valid) return
        let target = delegate?.glyph
        const top = target?.mapToItem(grid, 0, 0).y
        // A scrolled-away delegate may have been destroyed by GridView.
        // Keep its destination at the matching column's nearest visible edge.
        if (!target || top < 0 || top + target.height > grid.height) {
            edge.x = grid.x + (row % 3) * grid.cellWidth + Math.round((grid.cellWidth - edge.width) / 2)
            edge.y = grid.y + Math.max(0, Math.min(grid.height - edge.height, grid.originY - grid.contentY
                + Math.floor(row / 3) * grid.cellHeight + Math.round((grid.cellHeight - edge.height) / 2)))
            target = edge
        }
        const point = target.mapToGlobal(0, 0)
        // Publishing the group parent updates all its member windows.
        tasks.requestPublishDelegateGeometry(index, Qt.rect(Math.round(point.x), Math.round(point.y),
            target.width, target.height), target)
    }

    Item {
        id: edge
        width: root.iconSize
        height: width
    }
    onXChanged: scheduleGeometry()
    onYChanged: scheduleGeometry()
    onIconSizeChanged: scheduleGeometry()
    onVisibleChanged: scheduleGeometry()
    Connections {
        target: root.Window.window
        function onVisibleChanged() { root.scheduleGeometry() }
        function onXChanged() { root.scheduleGeometry() }
        function onYChanged() { root.scheduleGeometry() }
        function onScreenChanged() { root.scheduleGeometry() }
    }

    Tasks.ActivityInfo { id: activities }
    // Wayland places popups relative to the parent rectangle. Anchor just
    // outside the glass so neither popup covers a launcher or another row.
    Item {
        id: menuAnchor
        x: root.width + 18
        width: 1
        height: 1
    }
    TaskMenu {
        id: taskMenu
        parent: menuAnchor
        tasks: grid.model
        pinModel: typeof dockPanel === "undefined" ? null : dockPanel?.pinModel ?? null
    }
    TaskPreview {
        id: preview
        ink: root.ink
        dock: typeof dockPanel === "undefined" ? null : dockPanel?.previewDock ?? null
        candidate: hint.owner?.hovered ? hint.owner : null
        blocked: taskMenu.visible || grid.moving || !root.visible
    }
    Item {
        id: tipAnchor
        x: menuAnchor.x - width
        y: hint.owner ? Math.round(hint.owner.y - grid.contentY + (hint.owner.height - hint.implicitHeight) / 2) - 1 : 0
        width: 1
        height: 1
    }
    Controls.ToolTip {
        id: hint
        property var owner: null
        popupType: Controls.Popup.Window
        parent: tipAnchor
        x: 0
        y: 0
        text: owner?.Accessible.name ?? ""
        delay: 650
        visible: !!owner && !owner.grouped && !preview.available && !preview.showing
            && !taskMenu.visible && !owner.pressed && !grid.moving
            && (owner.hovered || owner.keyboardFocus)
    }
    Tasks.TasksModel {
        id: tasks
        launcherList: root.pins
        sortMode: Tasks.TasksModel.SortManual
        separateLaunchers: true
        launchInPlace: true
        hideActivatedLaunchers: true
        groupMode: Tasks.TasksModel.GroupApplications
        // KWin may show different virtual desktops on different screens.
        filterByCurrentVirtualDesktop: true
        activity: activities.currentActivity
        filterByActivity: !!activity
        function tasksChanged(): void {
            root.scheduleGeometry()
            marks.scheduleWindows()
        }
        Component.onCompleted: marks.scheduleWindows()
        onRowsInserted: tasksChanged()
        onRowsRemoved: tasksChanged()
        onRowsMoved: tasksChanged()
        onLayoutChanged: tasksChanged()
        onModelReset: tasksChanged()
        onActiveTaskChanged: marks.schedule()
        onDataChanged: (first, last, roles) => {
            if (!roles.length || roles.includes(Tasks.AbstractTasksModel.IsMinimized)
                    || roles.includes(Tasks.AbstractTasksModel.WinIdList))
                marks.scheduleWindows()
        }
    }

    // TasksModel replaces the launcher as the application starts. Keep
    // hover on the cell even while there's no button under the pointer.
    HoverHandler {
        id: pointer
        parent: grid
        blocking: false
    }

    GridView {
        id: grid
        objectName: "compactTasks"
        anchors.centerIn: parent
        // Force exactly three columns even at fractional screen scales.
        width: cellWidth * 3
        height: parent.height
        cellWidth: Math.max(1, Math.floor(root.width / 3))
        cellHeight: root.rowHeight
        readonly property int hoveredCell: {
            if (!pointer.hovered || moving || scrollBar.hovered) return -1
            const pos = pointer.point.position
            const row = Math.floor((pos.y + contentY - originY) / cellHeight)
            const col = Math.floor(pos.x / cellWidth)
            return row * 3 + (effectiveLayoutDirection === Qt.RightToLeft ? 2 - col : col)
        }
        // Keep release feedback on the same launcher if tasks move.
        property T.AbstractButton pressOwner: null
        property string pressKey: ""
        readonly property real pressTarget: pressOwner?.down ? .88 : 1
        property real pressOpacity: 1
        onPressTargetChanged: pressOpacity = pressTarget
        Behavior on pressOpacity {
            enabled: root.animate
            // Disabling a Behavior alone doesn't stop the previous animation.
            onEnabledChanged: if (!enabled) grid.pressOpacity = grid.pressTarget
            NumberAnimation {
                duration: Kirigami.Units.shortDuration
                easing.type: Easing.OutCubic
            }
        }
        model: tasks
        onXChanged: root.scheduleGeometry()
        onYChanged: root.scheduleGeometry()
        onWidthChanged: root.scheduleGeometry()
        onHeightChanged: root.scheduleGeometry()
        onContentYChanged: root.scheduleGeometry()
        onOriginYChanged: root.scheduleGeometry()
        boundsBehavior: Flickable.StopAtBounds
        snapMode: GridView.SnapToRow
        clip: true
        interactive: contentHeight > height
        // Use the free space beside the glyphs. The grid and its three
        // columns stay in place when a row appears or disappears.
        T.ScrollBar.vertical: T.ScrollBar {
            id: scrollBar
            objectName: "overflowBar"
            visible: grid.interactive
            interactive: true
            hoverEnabled: true
            width: 10
            leftPadding: 5
            rightPadding: 2
            topPadding: 3
            bottomPadding: 3
            minimumSize: Math.min(1, 16 / Math.max(1, availableHeight))
            stepSize: 1 / Math.max(1, Math.ceil(root.count / 3))
            snapMode: T.ScrollBar.SnapOnRelease
            Accessible.name: Qt.locale().name.startsWith("ru") ? "Прокрутить приложения" : "Scroll applications"
            contentItem: Rectangle {
                radius: width / 2
                color: root.ink
                opacity: scrollBar.pressed ? 1 : scrollBar.hovered || grid.moving ? .8 : .48
            }
        }
        keyNavigationEnabled: true
        activeFocusOnTab: count > 0
        readonly property var currentTask: currentItem
        Keys.onReturnPressed: currentTask?.activate()
        Keys.onEnterPressed: currentTask?.activate()
        Keys.onSpacePressed: currentTask?.activate()
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Menu && currentTask) {
                event.accepted = true
                if (!event.isAutoRepeat) taskMenu.showFor(currentTask, false)
            }
        }

        delegate: T.AbstractButton {
            id: task
            required property int index
            required property var model
            readonly property alias glyph: slot
            readonly property int childCount: model.ChildCount
            onChildCountChanged: root.scheduleGeometry()
            readonly property string motionKey: String(model.AppId || model.LauncherUrlWithoutIcon || "")
            readonly property bool starting: !!model.IsStartup
            onRunningChanged: { root.scheduleGeometry(); marks.schedule() }
            onSelectedChanged: marks.schedule()
            onStartingChanged: marks.schedule()
            onIndexChanged: marks.schedule()
            Component.onCompleted: { root.scheduleGeometry(); marks.schedule() }
            readonly property bool grouped: !!model.IsGroupParent && childCount > 1
            readonly property bool running: !!model.IsWindow || grouped
            readonly property bool selected: !!model.IsActive
            readonly property bool keyboardFocus: grid.activeFocus && GridView.isCurrentItem
            width: grid.cellWidth
            height: grid.cellHeight
            hoverEnabled: true
            focusPolicy: Qt.NoFocus
            Accessible.name: model.AppName || model.display || model.AppId || ""
            Accessible.description: grouped ? taskMenu.windowCount(childCount) : ""
            onHoveredChanged: if (hovered) hint.owner = task
            onKeyboardFocusChanged: if (keyboardFocus) hint.owner = task
            onDownChanged: if (down) {
                grid.pressKey = motionKey
                grid.pressOwner = task
            }
            onClicked: activate()
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: {
                    preview.dismiss()
                    taskMenu.showFor(task, false)
                }
            }

            function cycle(step: int): bool {
                if (!grouped || index < 0) return false
                const current = grid.model.activeTask
                const n = childCount
                const row = current.parent.row === index ? (current.row + n + step) % n
                    : step > 0 ? 0 : n - 1
                const child = grid.model.makeModelIndex(index, row)
                if (!child.valid) return false
                tasks.requestActivate(child)
                return true
            }

            function activate(): void {
                if (index < 0) return
                if (grouped) {
                    if (!preview.present(task)) taskMenu.showFor(task, true)
                    return
                }
                preview.dismiss()
                const item = grid.model.makeModelIndex(index)
                if (!item.valid) return
                if (!running && !starting) marks.launch(index)
                if (running && selected && model.IsMinimizable)
                    tasks.requestToggleMinimized(item)
                else tasks.requestActivate(item)
            }

            WheelHandler {
                target: null
                // A row composed entirely of groups must still let the
                // user reach the rest of the dock with the wheel.
                enabled: root.wheelEnabled && task.grouped && !grid.interactive
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                acceptedModifiers: Qt.NoModifier
                orientation: Qt.Vertical
                blocking: true
                property real remainder: 0
                onActiveChanged: if (!active) remainder = 0
                onWheel: event => {
                    const ticks = event.angleDelta.y ? event.angleDelta.y / 120 : event.pixelDelta.y / 45
                    if (!ticks) {
                        event.accepted = false
                        return
                    }
                    if (ticks * remainder < 0) remainder = 0
                    remainder += ticks
                    if (Math.abs(remainder) < 1) return
                    const step = remainder < 0 ? 1 : -1
                    remainder %= 1
                    event.accepted = task.cycle(step)
                }
            }

            background: Rectangle {
                anchors.fill: parent
                anchors.margins: 1
                radius: Math.min(14, height / 4)
                color: root.light ? "black" : "white"
                opacity: task.keyboardFocus ? .15 : 0
            }
            contentItem: Item {
                // KWin minimizes into this fixed rectangle. Only its artwork
                // grows, so neither the hit target nor DockInk moves.
                Item {
                    id: slot
                    anchors.centerIn: parent
                    width: root.iconSize
                    height: width
                    readonly property bool hot: task.index >= 0 && task.index === grid.hoveredCell
                    readonly property real extra: Math.max(0, Math.min(width * .16,
                        task.height - height - 10, task.width - width - (grid.interactive ? 10 : 6)))
                    property real progress: 0
                    onHotChanged: progress = hot && root.animate ? 1 : 0
                    Behavior on progress {
                        enabled: root.animate
                        onEnabledChanged: slot.progress = slot.hot && enabled ? 1 : 0
                        NumberAnimation {
                            duration: Math.round(Kirigami.Units.longDuration * (slot.hot ? .9 : 1.05))
                            easing.type: Easing.BezierSpline
                            easing.bezierCurve: [.22, .15, .20, 1, 1, 1]
                        }
                    }

                    // Resolve the high-resolution theme image once, then
                    // animate its transform without requesting new pixmaps.
                    Kirigami.Icon {
                        id: icon
                        objectName: "taskIcon"
                        anchors.centerIn: parent
                        anchors.alignWhenCentered: false
                        width: Math.max(1, Math.ceil(slot.width * 1.5))
                        height: width
                        readonly property real responseScale: marks.reactionFor(task)?.factor ?? 1
                        scale: (slot.width + slot.extra * slot.progress) / width * responseScale
                        opacity: task.motionKey === grid.pressKey && (!grid.pressOwner || grid.pressOwner === task)
                            ? grid.pressOpacity : 1
                        readonly property real lift: marks.motionFor(task)?.lift ?? 0
                        transform: [
                            Translate { y: root.animate ? -3.8 * icon.lift : 0 },
                            Scale {
                                origin.x: icon.width / 2
                                origin.y: icon.height / 2
                                xScale: 1 - (root.animate ? .52 * (1 - icon.opacity) : 0)
                                yScale: xScale
                            }
                        ]
                        roundToIconSize: false
                        animated: false
                        active: false
                        smooth: true
                        // Only the RC compass in Left is a monochrome action.
                        // Keep the browser artwork and other application icons intact.
                        readonly property bool focusMark: ["org.saiko.Focus", "org.saiko.Focus.desktop",
                            "saiko-focus"].includes(ActionIcon.name(task.model))
                        isMask: focusMark
                        Binding {
                            target: icon
                            property: "color"
                            when: icon.focusMark
                            value: root.ink
                        }
                        readonly property string alternate: root.dockInk.alternate(task.model)
                        readonly property string inlay: root.brightName(task.model)
                        readonly property bool useAlternate: !!alternate && root.dockInk.brightFor(slot)
                        readonly property string baseName: useAlternate && inlay === "utilities-terminal"
                            ? "saiko-dock-utilities-terminal" : inlay
                        source: task.model.AppId === "org.kde.plasmashell" ? "start-here-kde"
                            : baseName ? "saiko-rail-bright-" + baseName
                            : useAlternate ? alternate : ActionIcon.source(task.model)
                        fallback: baseName || "application-x-executable"

                        // Keep the native hover feedback for reduced motion.
                        Kirigami.Icon {
                            objectName: "taskHighlight"
                            anchors.fill: parent
                            roundToIconSize: false
                            active: true
                            animated: false
                            visible: !root.animate && slot.hot
                            id: feedback
                            isMask: icon.focusMark
                            Binding {
                                target: feedback
                                property: "color"
                                when: icon.focusMark
                                value: root.ink
                            }
                            source: visible ? icon.source : ""
                            fallback: icon.fallback
                            opacity: .265
                        }
                    }
                }
            }
        }
    }
    TaskMarks {
        id: marks
        anchors.fill: grid
        view: grid
        ink: root.ink
        accent: root.accent
        // The launcher menu covers the grid by disabling it at zero opacity.
        animate: root.animate && root.enabled && root.visible && root.opacity > 0
            && !!root.Window.window?.visible && root.Window.window.visibility !== Window.Minimized
    }
}
