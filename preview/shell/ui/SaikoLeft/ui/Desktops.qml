// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "ActionIcon.js" as ActionIcon
import QtQuick.Templates as T
import QtQuick.Controls as Controls
import org.kde.taskmanager as Tasks
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import QtQuick.Effects

Item {
    id: root

    property color ink: palette.windowText
    property real windowOpacity: 1
    readonly property int count: desktops.desktopIds.length
    required property var controller
    readonly property bool russian: Qt.locale().name.split("_")[0] === "ru"
    property string outputName
    property var activeId
    readonly property int currentIndex: desktops.desktopIds.indexOf(activeId)
    readonly property int capacity: Math.max(4, Math.floor(width / 38))
    readonly property bool paging: count > capacity
    readonly property int pageSize: paging ? capacity - 2 : capacity
    readonly property int pageStart: Math.floor(Math.max(0, currentIndex) / pageSize) * pageSize

    readonly property rect output: Qt.rect(Screen.virtualX, Screen.virtualY, Screen.width, Screen.height)
    readonly property int inset: 8
    readonly property bool motion: Kirigami.Units.shortDuration > 0
        && (typeof profile === "undefined" || (profile.motion ?? 100) > 0)
    component Settle: NumberAnimation {
        duration: Math.round(Kirigami.Units.shortDuration * 1.15)
        easing.type: Easing.BezierSpline
        easing.bezierCurve: [.18, .77, .25, 1, 1, 1]
    }
    implicitWidth: count * 72 + 2 * inset
    implicitHeight: count > 1 ? 48 : 0
    visible: count > 1

    function sync(): void {
        activeId = (outputName && desktops.currentDesktopByScreenName(outputName)) || desktops.currentDesktop
    }
    Component.onCompleted: sync()
    onOutputNameChanged: sync()
    Tasks.VirtualDesktopInfo {
        id: desktops
        onCurrentDesktopChanged: root.sync()
        onDesktopIdsChanged: root.sync()
        onCurrentDesktopForScreenChanged: name => { if (root.outputName === name) root.sync() }
    }

    function activate(position: int): void {
        if (position < 0 || position >= count || position === currentIndex) return
        // The host targets the output carrying this panel, even if another has focus.
        controller.activateDesktop(desktops, desktops.desktopIds[position])
    }

    // Keep logical coordinates independent of the screen's fractional scale.
    // Two samples per logical pixel give the small corners a smooth edge.
    component WindowMap: Canvas {
        id: drawing
        required property var windows
        required property rect output
        required property color ink
        anchors.centerIn: parent
        anchors.alignWhenCentered: false
        width: parent.width * 2
        height: parent.height * 2
        scale: .5
        smooth: true
        antialiasing: true
        onInkChanged: if (visible) requestPaint()
        onVisibleChanged: if (visible) requestPaint()

        // Wayland can clear LastActivated while switching desktops. Keep
        // the most recently focused delegate on this output until it leaves
        // the model. Fall back to the task timestamps and stacking order.
        property QtObject lastFocused
        readonly property bool canPreview: {
            for (let i=0; i<symbols.count; ++i) {
                const task = symbols.objectAt(i)
                if (task?.eligible && !task.minimized) return true
            }
            return false
        }
        readonly property QtObject representative: {
            let recent = null
            for (let i = 0; i < symbols.count; ++i) {
                const task = symbols.objectAt(i)
                if (!task?.eligible) continue
                if (task.focused || task === lastFocused) return task
                if (!recent || task.activated > recent.activated ||
                        (task.activated === recent.activated && task.order > recent.order))
                    recent = task
            }
            return recent
        }

        function footprint(frame: rect): rect {
            // Reserve a small gap even for a maximized window.
            const pad = 3
            const sx = (width - 2*pad) / Math.max(1, output.width)
            const sy = (height - 2*pad) / Math.max(1, output.height)
            const x = frame.x - output.x
            const y = frame.y - output.y
            const left = Math.max(0, Math.round(x * sx))
            const top = Math.max(0, Math.round(y * sy))
            const right = Math.min(width - 2*pad, Math.round((x + frame.width) * sx))
            const bottom = Math.min(height - 2*pad, Math.round((y + frame.height) * sy))
            return Qt.rect(pad + left, pad + top, right - left, bottom - top)
        }

        Instantiator {
            id: symbols
            model: drawing.windows
            onObjectAdded: if (drawing.visible) drawing.requestPaint()
            onObjectRemoved: if (drawing.visible) drawing.requestPaint()
            delegate: QtObject {
                required property var model
                readonly property int order: model.StackingOrder ?? 0
                readonly property bool focused: !!model.IsActive
                readonly property bool eligible: !!model.IsWindow && !model.SkipPager
                readonly property real activated: Number(model.LastActivated) || 0
                readonly property bool minimized: !!model.IsMinimized
                readonly property rect area: drawing.visible && eligible && !minimized && model.Geometry
                    ? drawing.footprint(model.Geometry) : Qt.rect(0,0,0,0)
                onAreaChanged: if (drawing.visible) drawing.requestPaint()
                onOrderChanged: if (drawing.visible) drawing.requestPaint()
                onFocusedChanged: {
                    if (focused && eligible) drawing.lastFocused = this
                    if (drawing.visible) drawing.requestPaint()
                }
                Component.onCompleted: if (focused && eligible) drawing.lastFocused = this
            }
        }

        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            const stack = Array.from({length: symbols.count}, (_, i) => symbols.objectAt(i))
                .filter(s => s && s.area.width > 0 && s.area.height > 0)
                .sort((a,b) => a.order - b.order)

            // Replace covered pixels within this canvas. Overlapping windows
            // never accumulate opacity, even when their frames coincide.
            ctx.globalCompositeOperation = "copy"
            ctx.fillStyle = ink
            const levels = [.43, .28, .16]
            for (let i = 0; i < stack.length; ++i) {
                const r = stack[i].area
                const radius = Math.min(5, r.width/4, r.height/4)
                const depth = stack.length - 1 - i
                ctx.globalAlpha = stack[i].focused ? .55 : levels[Math.min(depth, levels.length - 1)]
                ctx.beginPath()
                ctx.roundedRect(r.x, r.y, r.width, r.height, radius, radius)
                ctx.fill()
            }
        }
    }

    Tasks.ActivityInfo { id: activities }
    // Keep the date and weather unobstructed even on a short screen.
    Item {
        id: tipAnchor
        x: root.width + 10
        y: Math.round((root.height - hint.implicitHeight) / 2) - 1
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
        delay: 450
        visible: !!owner && owner.enabled && owner.visible && (owner.hovered || owner.visualFocus)
        text: owner?.name ?? ""
    }
    Row {
        id: strip
        anchors.centerIn: parent
        readonly property int slots: root.paging ? root.capacity : root.count
        readonly property real slotWidth: Math.max(1, (root.width - 2 * root.inset) / Math.max(1, slots))
        readonly property int onPage: Math.max(1, Math.min(root.pageSize, root.count - root.pageStart))

        Repeater {
            model: root.visible ? strip.slots : 0

            delegate: T.AbstractButton {
                id: button
                required property int index
                readonly property bool previous: root.paging && index === 0
                readonly property bool next: root.paging && index === strip.slots - 1
                readonly property bool arrow: previous || next
                readonly property int position: root.pageStart + index - (root.paging ? 1 : 0)
                readonly property bool selected: !arrow && position === root.currentIndex
                readonly property string name: desktops.desktopNames[position]
                    || (root.russian ? "Рабочий стол " : "Desktop ") + (position + 1)

                objectName: "desktopSlot" + index
                width: arrow || !root.paging ? strip.slotWidth : strip.slotWidth * root.pageSize / strip.onPage
                height: root.height
                enabled: position >= 0 && position < root.count
                visible: arrow || enabled
                hoverEnabled: true
                Accessible.name: enabled ? name : ""
                Accessible.selected: selected
                onHoveredChanged: if (hovered) hint.owner = button
                onVisualFocusChanged: if (visualFocus) hint.owner = button
                onClicked: root.activate(position)
                // While carrying a shelf item, dwell to switch desks without
                // consuming the drop or letting the pager move the original.
                DropArea {
                    id: dwell
                    anchors.fill: parent
                    enabled: typeof fileShelf !== "undefined" && !!fileShelf?.outgoing
                    onDropped: drop => { drop.accepted = false }
                    Timer {
                        running: dwell.containsDrag && !button.selected && button.enabled
                        interval: 450
                        onTriggered: root.activate(button.position)
                    }
                }

                contentItem: Loader {
                    active: button.visible
                    sourceComponent: button.arrow ? arrowLabel : miniature
                }
                Component {
                    id: arrowLabel
                    Text {
                        text: button.previous ? "‹" : "›"
                        color: root.ink
                        opacity: button.enabled ? 1 : .25
                        font.pixelSize: 18
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                Component {
                    id: miniature
                    Item {
                        // Alpha mask only. Keep the pager's translucent window
                        // symbols at their original opacity inside the arc.
                        Rectangle {
                            id: clipMask
                            visible: false
                            antialiasing: true
                            layer.enabled: cell.layer.enabled
                            layer.smooth: true
                            width: cell.width
                            height: cell.height
                            radius: height / 2
                        }
                        // No extra background behind inactive app icons. A hover
                        // or keyboard focus reveals the normal window outlines.
                        Item {
                            id: cell
                            anchors.centerIn: parent
                            width: parent.width - 1
                            height: parent.height - 2 * root.inset
                            readonly property bool preview: button.hovered || button.visualFocus
                            property real detail: preview && map.canPreview ? 1 : 0
                            property real selection: button.selected ? 1 : 0
                            Behavior on detail { enabled: root.motion; Settle {} }
                            Behavior on selection { enabled: root.motion; Settle {} }
                            layer.enabled: preview || detail > 0 || selection > 0 || !map.representative
                            layer.smooth: true
                            layer.effect: MultiEffect {
                                autoPaddingEnabled: false
                                maskEnabled: true
                                maskSource: clipMask
                                // Preserve partial coverage on the curved edge.
                                maskThresholdMin: 0.5
                                maskSpreadAtMin: 1
                            }

                            Tasks.TasksModel {
                                id: cellWindows
                                groupMode: Tasks.TasksModel.GroupDisabled
                                sortMode: Tasks.TasksModel.SortDisabled
                                virtualDesktop: desktops.desktopIds[button.position] ?? ""
                                filterByVirtualDesktop: true
                                screenGeometry: root.output
                                filterByScreen: true
                                activity: activities.currentActivity
                                filterByActivity: !!activity
                                // A minimized app still belongs to this desktop.
                                // Its window has no visible footprint in the map.
                                filterMinimized: false
                            }
                            KSvg.FrameSvgItem {
                                anchors.fill: parent
                                imagePath: "widgets/pager"
                                prefix: cell.selection > 0 ? "active" : cell.preview ? "hover" : "normal"
                                opacity: cell.selection > 0 ? .82 * cell.selection
                                        : cell.preview ? .9 : .65
                                visible: cell.selection > 0 || cell.preview || !map.representative
                            }
                            WindowMap {
                                id: map
                                visible: cell.detail > 0
                                windows: cellWindows
                                opacity: root.windowOpacity * Math.max(0, (cell.detail-.34)/.66)
                                ink: root.ink
                                output: root.output
                            }
                        }
                        // Keep the glyph outside the off-screen mask: KWin can
                        // render the themed icon at the fractional display scale.
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            source: ActionIcon.source(map.representative?.model)
                            visible: !!map.representative && opacity > 0
                            width: Math.max(1, Math.min(cell.width - 6, 24))
                            // Leave the app identifiable when the window map
                            // has little contrast against the scene. The glyph
                            // stays inside the same button throughout the move.
                            anchors.horizontalCenterOffset: Math.max(0, cell.width / 2 - 12) * cell.detail
                            anchors.verticalCenterOffset: Math.max(0, cell.height / 2 - 10) * cell.detail
                            scale: ((20 + 4*cell.selection) * (1-cell.detail) + 15*cell.detail)/24
                            height: width
                            smooth: true
                            animated: false
                            roundToIconSize: false
                            opacity: (.86 + .14 * cell.selection)
                                * (map.representative?.minimized ? .76 : 1)
                        }
                    }
                }
            }
        }
    }

    WheelHandler {
        target: null
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        acceptedModifiers: Qt.NoModifier
        orientation: Qt.Vertical
        blocking: true
        property real remainder: 0
        onActiveChanged: if (!active) remainder = 0
        onWheel: event => {
            const ticks = event.angleDelta.y ? event.angleDelta.y / 120 : event.pixelDelta.y / 45
            if (!ticks || root.currentIndex < 0 || root.count < 2) {
                event.accepted = false
                return
            }
            if (ticks * remainder < 0) remainder = 0
            remainder += ticks
            const steps = Math.trunc(remainder)
            if (!steps) return
            remainder -= steps
            const index = root.currentIndex - steps
            root.activate(desktops.navigationWrappingAround
                ? ((index % root.count) + root.count) % root.count
                : Math.max(0, Math.min(root.count - 1, index)))
        }
    }
}
