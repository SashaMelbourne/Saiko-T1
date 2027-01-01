// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.taskmanager as Tasks
import org.kde.kirigami as Kirigami

// A launcher, its startup task and its first window are different model
// items. Keep the visual state on the grid while Plasma replaces delegates.
Item {
    id: marks
    required property GridView view
    required property color ink
    required property color accent
    required property bool animate
    clip: true
    readonly property int duration: Kirigami.Units.longDuration
    property int active: -1
    property var launches: []
    property var flags: []
    readonly property real offset: view.originY - view.contentY
    function centerX(i: int): real {
        const col = i % 3
        return ((view.effectiveLayoutDirection === Qt.RightToLeft ? 2 - col : col) + .5) * view.cellWidth
    }
    function markY(i: int): real {
        return (Math.floor(i / 3) + 1) * view.cellHeight - 7
    }
    function schedule(): void { Qt.callLater(marks.sync) }
    function taskAt(i: int): var { return view.itemAtIndex(i) }
    function sync(): void {
        if (!view) return
        const states = []
        let next = -1
        for (let i = 0; i < view.count; ++i) {
            const item = taskAt(i)
            states.push(item?.running ? 1 : item?.starting ? 2 : 0)
            if (item?.selected && item.running) next = i
        }
        flags = states
        active = next
    }
    // A grouped task only reports IsMinimized once its last window is
    // minimized. Track the children by Wayland window id, never by row.
    property var minimized: new Map()
    property var reactions: []
    property real pendingSince: 0
    function scheduleWindows(): void {
        if (!pendingSince) pendingSince = Date.now()
        Qt.callLater(marks.observeWindows)
    }
    function observeWindows(): void {
        const startedAt = pendingSince || Date.now()
        pendingSince = 0
        const tasks = view?.model
        if (!tasks?.makeModelIndex) return
        const role = Tasks.AbstractTasksModel
        const seen = new Map()
        for (let row = 0; row < view.count; ++row) {
            const parent = tasks.makeModelIndex(row)
            if (!tasks.data(parent, role.IsWindow) && !tasks.data(parent, role.IsGroupParent)) continue
            const children = tasks.data(parent, role.ChildCount) || 0
            let change = null
            for (let n = 0; n < Math.max(1, children); ++n) {
                const index = children ? tasks.makeModelIndex(row, n) : parent
                const ids = tasks.data(index, role.WinIdList)
                if (!ids?.length) continue
                const key = String(ids[0])
                const down = !!tasks.data(index, role.IsMinimized)
                if (minimized.has(key) && minimized.get(key) !== down) change = {key, down}
                seen.set(key, down)
            }
            // One response per glyph even when a group changes in one frame.
            if (change && animate) react(taskAt(row), change.key, change.down, startedAt)
        }
        minimized = seen
    }
    function reactionFor(task: var): var {
        if (!reactions.length) return null
        const ids = Array.from(task?.model?.WinIdList ?? [], String)
        return reactions.find(k => ids.includes(k.key)) ?? null
    }
    function react(task: var, key: string, down: bool, startedAt: real): void {
        if (!animate || !task || !key || task.index < 0 || !task.visible) return
        const y = Math.floor(task.index / 3) * view.cellHeight + offset
        if (y + view.cellHeight <= 0 || y >= view.height) return
        let hit = reactionFor(task)
        if (!hit) {
            hit = response.createObject(marks, {key})
            reactions = reactions.concat(hit)
        }
        hit.play(key, down, startedAt)
    }
    Component {
        id: response
        SequentialAnimation {
            id: hit
            required property string key
            property real factor: 1
            readonly property int unit: Kirigami.Units.shortDuration
            property real startTime: 0
            // Plasma can miss frames while KWin keeps moving the window.
            // Track the time since the model change, not the number of frames.
            property FrameAnimation approach: FrameAnimation {
                onTriggered: {
                    const elapsed = Math.max(elapsedTime * 1000, Date.now() - hit.startTime)
                    const t = Math.min(1, (elapsed / hit.unit - .95) / .8)
                    if (t <= 0) return
                    // Preserve at least one intermediate step after a long stall.
                    hit.factor = Math.max(hit.factor - .05, .92 + .04 * (1 + Math.cos(Math.PI * t)))
                    if (t >= 1 && hit.factor <= .92) {
                        stop()
                        hit.start()
                    }
                }
            }
            function play(windowKey: string, down: bool, startedAt: real): void {
                const arrive = down && !running && !approach.running
                approach.stop()
                stop()
                key = windowKey
                // Reversals start from the exact scale already on screen.
                first.to = down ? .92 : 1.035
                first.duration = arrive ? 0 : Math.round(unit * (down ? .8 : .58))
                next.to = down ? 1.04 : .958
                next.duration = Math.round(unit * (down ? 1.04 : .78))
                settle.duration = Math.round(unit * (down ? 1.44 : .94))
                startTime = startedAt
                if (arrive) approach.start()
                else start()
            }
            NumberAnimation { id: first; target: hit; property: "factor"; easing.type: Easing.InOutSine }
            NumberAnimation { id: next; target: hit; property: "factor"; easing.type: Easing.InOutSine }
            NumberAnimation { id: settle; target: hit; property: "factor"; to: 1; easing.type: Easing.InOutSine }
            onFinished: {
                marks.reactions = marks.reactions.filter(entry => entry !== hit)
                hit.destroy()
            }
        }
    }

    // A disabled Behavior lets an in-flight transition run to its old target.
    // Own the animation so disabling motion also snaps the current frame.
    component Tween: NumberAnimation {
        id: tween
        required property real goal
        required property bool animate
        property real value: 0
        property bool ready: false
        target: tween
        property: "value"
        easing.type: Easing.OutCubic
        Component.onCompleted: { value = goal; ready = true }
        onGoalChanged: {
            if (!ready) return
            stop()
            if (!animate || value === goal) value = goal
            else { to = goal; start() }
        }
        onAnimateChanged: if (!animate) { stop(); value = goal }
    }

    // Only launches in flight have an animation. Follow the same application
    // through a delegate replacement without lending its lift to another row.
    function launch(i: int): void {
        if (!animate || i < 0 || i >= view.count) return
        const task = taskAt(i)
        if (!task?.motionKey) return
        let kick = motionFor(task)
        if (!kick) {
            kick = launchMotion.createObject(marks, { key: task.motionKey, owner: task })
            launches = launches.concat(kick)
        }
        kick.owner = task
        kick.restart()
    }
    function motionFor(task: var): var {
        // Prefer the actual delegate. Two pins can resolve to the same desktop file.
        return launches.find(k => k.key === task.motionKey && k.owner === task)
            ?? launches.find(k => k.key === task.motionKey && (!k.owner || k.owner.index < 0
                || k.owner.motionKey !== k.key || taskAt(k.owner.index) !== k.owner))
    }
    onAnimateChanged: if (!animate) {
        for (const kick of launches) { kick.stop(); kick.destroy() }
        launches = []
        for (const hit of reactions) { hit.approach.stop(); hit.stop(); hit.destroy() }
        reactions = []
    }
    Component {
        id: launchMotion
        SequentialAnimation {
            id: kick
            required property string key
            required property Item owner
            property real lift: 0
            NumberAnimation { target: kick; property: "lift"; to: 1; duration: marks.duration * .54; easing.type: Easing.OutCubic }
            NumberAnimation { target: kick; property: "lift"; to: 0; duration: marks.duration * 1.2; easing.type: Easing.OutBack; easing.overshoot: 1.3 }
            onFinished: {
                marks.launches = marks.launches.filter(k => k !== kick)
                kick.destroy()
            }
        }
    }
    Connections {
        target: marks.view
        function onCountChanged() { marks.schedule() }
        function onMovementEnded() { marks.schedule() }
    }

    Repeater {
        model: marks.view.count
        delegate: Rectangle {
            id: dot
            required property int index
            objectName: "taskMark"
            readonly property int stateCode: marks.flags[index] ?? 0
            visible: opacity > 0
            color: stateCode === 2 ? marks.accent : marks.ink
            // One lift on activation. No animation clock while a startup task waits.
            width: 4
            height: 4
            radius: 2
            x: Math.round(marks.centerX(index) - width / 2)
            y: marks.offset + marks.markY(index)
            opacity: fade.value
            scale: opacity > 0 ? 1 : .5
            Tween {
                id: fade
                goal: marks.active === dot.index || !dot.stateCode ? 0 : .78
                animate: marks.animate && dot.stateCode !== 2
                duration: marks.duration * .6
            }
        }
    }
    Rectangle {
        id: selected
        property int last: -1
        readonly property real center: horizontal.value
        readonly property real line: vertical.value
        readonly property real strength: reveal.value
        objectName: "activeMark"
        x: center - width / 2
        y: marks.offset + line
        height: 4
        width: 4 + 14 * strength
        radius: 2
        color: marks.accent
        opacity: strength
        Tween {
            id: reveal
            animate: marks.animate
            goal: marks.active >= 0 ? 1 : 0
            duration: marks.duration * .7
        }
        Tween {
            id: horizontal
            animate: marks.animate && selected.strength > 0
            goal: marks.centerX(selected.last)
            duration: marks.duration * 1.12
        }
        Tween {
            id: vertical
            animate: marks.animate && selected.strength > 0
            goal: marks.markY(selected.last)
            duration: marks.duration
        }
    }
    onActiveChanged: if (active >= 0) selected.last = active
}
