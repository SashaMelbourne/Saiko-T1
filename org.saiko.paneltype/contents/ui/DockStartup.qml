pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg

// Keep the native Task.qml delegate and all its drag/drop handlers.
QtObject {
    id: root
    required property var dock
    property var settings: ({})
    property bool editing: false
    readonly property var list: dock?.taskList ?? null
    readonly property var model: dock?.tasksModel ?? null
    readonly property real motion: Kirigami.Units.longDuration / 200
    readonly property bool animate: settings.enabled !== false && settings.dockStartup !== false && motion > 0 && !editing
    readonly property bool scroll: settings.enabled !== false && settings.dockWheel !== false && !editing && !dock?.dragSource

    function cycle(row: int, count: int, direction: int): bool {
        if (!scroll || !model || count < 2 || row < 0 || !direction) return false
        const current = model.activeTask
        const active = current?.parent?.row === row ? current.row : -1
        const next = active < 0 ? (direction > 0 ? 0 : count - 1) : (count + active + direction) % count
        const index = model.makeModelIndex(row, next)
        if (!index?.valid) return false
        model.requestActivate(index)
        return true
    }

    property PanelItems launchers: PanelItems {
        items: Array.from(root.list?.children ?? []).filter(task => "inPopup" in task && !task.inPopup)
        delegate: Item {
            id: taskStyle
            required property var targetItem
            // Qt requires a real QQuickItem parent at handler construction.
            // This item has no input handlers besides the vertical wheel.
            parent: targetItem
            anchors.fill: parent
            readonly property var task: targetItem?.model
            readonly property var box: Array.from(targetItem?.children ?? []).find(child =>
                child instanceof Loader && typeof child.adjustMargin === "function") ?? null
            readonly property var glyph: Array.from(box?.children ?? []).find(child =>
                child instanceof Kirigami.Icon) ?? null
            readonly property var frame: Array.from(targetItem?.children ?? []).find(child =>
                child instanceof KSvg.FrameSvgItem && "basePrefix" in child) ?? null

            // Desktop and wallpaper settings are plasmashell windows. Its
            // .desktop entry advertises plasma-symbolic for small controls.
            // Resolve the painted Plasma logo only inside the dock.
            property bool attached: false
            function attach(): void {
                attached = true
                syncMark()
            }
            property Binding shellIcon: Binding {
                target: taskStyle.glyph
                property: "source"
                when: taskStyle.attached && !!target && taskStyle.task?.AppId === "org.kde.plasmashell"
                value: "start-here-kde"
                restoreMode: Binding.RestoreBindingOrValue
            }

            // KSvg anchors the stock overlay to the first icon of a labelled
            // task. Icon-only tasks can grow or shrink with panel spacing.
            // Move just the artwork, never the input frame or progress bar.
            readonly property string markId: "saikot1-" + (frame?.usedPrefix ?? "") + "-mark"
            // Wait for the native frame to pick its final prefix and theme.
            property bool showMark: false
            function syncMark(): void { showMark = !!box && !!frame && frame.hasElement(markId) }
            Component.onCompleted: Qt.callLater(attach)
            onMarkIdChanged: Qt.callLater(syncMark)
            onBoxChanged: Qt.callLater(syncMark)
            Connections {
                target: taskStyle.frame
                function onRepaintNeeded(): void { Qt.callLater(taskStyle.syncMark) }
            }
            KSvg.SvgItem {
                imagePath: taskStyle.frame?.imagePath ?? ""
                elementId: taskStyle.markId
                visible: taskStyle.showMark
                width: 16
                height: 6
                x: taskStyle.box ? taskStyle.box.x + (taskStyle.box.width - width) / 2 : 0
                y: taskStyle.frame?.y ?? 0
            }
            property Binding hideNativeMark: Binding {
                target: taskStyle.frame
                property: "opacity"
                when: taskStyle.showMark && !!target
                value: 0
                restoreMode: Binding.RestoreBindingOrValue
            }
            readonly property var spinner: task?.IsStartup ? Array.from(box?.children ?? []).find(child =>
                child instanceof Loader && child.item instanceof T.BusyIndicator) ?? null : null
            property bool ready: false
            onSpinnerChanged: {
                ready = false
                if (spinner) Qt.callLater(arm)
            }
            function arm(): void { ready = !!spinner }
            // Some styles set BusyIndicator.visible themselves on load. Hide
            // just its enclosing loader, leaving the rest of the box untouched.
            property Binding hideRing: Binding {
                target: taskStyle.spinner
                property: "visible"
                when: taskStyle.ready && !!target
                value: false
                restoreMode: Binding.RestoreBindingOrValue
            }

            // One small lift per launch. Preserve the icon box, hit target,
            // badges and focus frame, including on fractional-scale screens.
            property real offset: 0
            readonly property bool lifted: !!glyph && root.animate && offset > 0
            property SequentialAnimation lift: SequentialAnimation {
                running: root.animate && !!taskStyle.glyph && !!taskStyle.task?.IsStartup
                alwaysRunToEnd: true
                NumberAnimation {
                    target: taskStyle
                    property: "offset"
                    from: 0
                    to: Math.min(3, (taskStyle.glyph?.height ?? 0) * .075)
                    duration: Math.round(160 * root.motion)
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    target: taskStyle
                    property: "offset"
                    to: 0
                    duration: Math.round(230 * root.motion)
                    easing.type: Easing.InOutSine
                }
            }
            property Binding liftTop: Binding {
                target: taskStyle.glyph
                property: "anchors.topMargin"
                when: taskStyle.lifted
                value: -taskStyle.offset
                restoreMode: Binding.RestoreBindingOrValue
            }
            property Binding liftBottom: Binding {
                target: taskStyle.glyph
                property: "anchors.bottomMargin"
                when: taskStyle.lifted
                value: taskStyle.offset
                restoreMode: Binding.RestoreBindingOrValue
            }

            // A plain vertical step on a group cycles that group alone.
            // Modifiers, single tasks and launchers remain native.
            WheelHandler {
                id: wheel
                target: null
                enabled: root.scroll && !!taskStyle.task?.IsGroupParent && taskStyle.task.ChildCount > 1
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
                    event.accepted = root.cycle(taskStyle.targetItem.index, taskStyle.task.ChildCount, step)
                }
            }
        }
    }
}
