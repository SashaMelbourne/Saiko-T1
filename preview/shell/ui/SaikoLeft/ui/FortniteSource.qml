// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQml.Models
import org.kde.taskmanager as Tasks

// No window, focus, input handlers, periodic timers, probes, device writes or network traffic.
// Passing fixture (including an empty object) disables all native data loaders.
Item {
    id: stream
    visible: false
    property bool active: true
    property var fixture: null
    property var thermalSource: null  // lab.thermalSource, reused rather than subscribed twice
    property rect outputRect: Qt.rect(Screen.virtualX, Screen.virtualY, Screen.width, Screen.height)
    property bool monitor: onOutput && !minimized && !fullscreen
    readonly property bool nativeMode: active && fixture === null
    // A verified, currently running game service is a positive signal even on
    // Wine sessions without a usable AppId. No title, launcher or process guess.
    Loader {
        id: report
        active: stream.nativeMode
        sourceComponent: FortniteProfile {}
    }
    readonly property string profilePhase: fixture !== null ? (fixture?.phase ?? "unknown") : (report.item?.phase ?? "unknown")
    readonly property bool profileConfirmed: active && profilePhase === "capped"
    // Keep a short hand-off between disappearing and recreated windows.
    // These are one-shot event timers. Neither one polls tasks or systemd.
    readonly property bool signalPresent: active && ((flags & 1) !== 0 || profileConfirmed)
    property bool running: false
    property int lastFlags: 0
    property int transitionMs: 0
    readonly property bool switching: commit.running
    // Keep eligibility available during the short commit, before running changes.
    readonly property bool hasClient: (lastFlags & 1) !== 0
    readonly property bool localClient: (lastFlags & 2) !== 0
    readonly property bool visibleClient: (lastFlags & 4) !== 0
    readonly property bool fullClient: (lastFlags & 16) !== 0
    readonly property bool canPresent: hasClient ? localClient && visibleClient && !fullClient : profileConfirmed
    readonly property bool serviceOnly: running && !hasClient
    readonly property bool onOutput: running && localClient
    readonly property bool minimized: onOutput && !visibleClient
    readonly property bool focused: onOutput && (lastFlags & 8) !== 0
    readonly property bool fullscreen: onOutput && fullClient
    function reconcile(): void {
        if (!active) {
            settle.stop(); commit.stop()
            running=false; lastFlags=0
            return
        }
        if (signalPresent) lastFlags=flags
        if (signalPresent === running) { settle.stop(); commit.stop(); return }
        if (!settle.running && !commit.running) settle.start()
    }
    function finish(): void {
        running=active && signalPresent
        if (!running) lastFlags=0
    }
    onActiveChanged: Qt.callLater(reconcile)
    onSignalPresentChanged: Qt.callLater(reconcile)
    onFlagsChanged: Qt.callLater(reconcile)
    Component.onCompleted: Qt.callLater(reconcile)
    Timer {
        id: settle
        interval: stream.running ? 680 : 240
        onTriggered: {
            if (!stream.active || stream.running === stream.signalPresent) return
            if (stream.transitionMs > 0) commit.start()
            else stream.finish()
        }
    }
    Timer { id: commit; interval: Math.max(1,stream.transitionMs); onTriggered: stream.finish() }
    readonly property bool collecting: active && monitor
    readonly property real cpu: collecting ? temperature(thermalSource?.cpuTemperature) : NaN
    readonly property real gpu: collecting ? temperature(thermalSource?.gpuTemperature) : NaN
    function temperature(value: var): real {
        return Number.isFinite(value) ? Math.round(value) : NaN
    }
    function sameOutput(area: var): bool {
        return !!area && area.width > 0 && area.height > 0
            && area.x === outputRect.x && area.y === outputRect.y
            && area.width === outputRect.width && area.height === outputRect.height
    }

    Loader {
        id: tasks
        active: stream.nativeMode
        sourceComponent: Tasks.TasksModel {
            groupMode: Tasks.TasksModel.GroupDisabled
            sortMode: Tasks.TasksModel.SortDisabled
            filterByCurrentVirtualDesktop: false
            filterByActivity: false
            filterByScreen: false
            filterMinimized: false
        }
    }

    // Only the two eligibility roles are bound for unrelated windows.
    // No application titles, launcher arguments, PIDs or window thumbnails.
    component Candidate: QtObject {
        required property var model
        readonly property var task: Array.isArray(stream.fixture?.windows) ? model?.modelData : model
        readonly property bool matches: !!task?.IsWindow
            && /^fortniteclient-win64-shipping\.exe(\.desktop)?$/i.test(task.AppId ?? "")
        readonly property bool discordClient: stream.collecting && !!task?.IsWindow
            && /^(?:com\.discordapp\.)?discord(?:\.desktop)?$/i.test(task.AppId ?? "")
        readonly property bool local: matches && stream.sameOutput(task.ScreenGeometry)
        readonly property bool shown: local && task.IsMinimized === false
        readonly property bool current: shown && !!task.IsActive
        readonly property bool full: shown && !!task.IsFullScreen
    }
    Instantiator {
        id: windows
        active: stream.active
        model: stream.fixture !== null ? (stream.fixture?.windows ?? []) : tasks.item
        delegate: Candidate {}
    }

    // Explicit user action only. Never infer voice status from a window.
    readonly property int discordRow: {
        if (!collecting || (Array.isArray(fixture?.windows) && !fixture.windows.length)) return -1
        for (let i=0; i<windows.count; ++i) {
            const window = windows.objectAt(i) as Candidate
            if (window?.discordClient) return i
        }
        return -1
    }
    function showExistingDiscord(): void {
        if (!nativeMode || discordRow < 0 || !tasks.item) return
        const window = windows.objectAt(discordRow) as Candidate
        const model = tasks.item as Tasks.TasksModel
        if (window?.discordClient && model) model.requestActivate(model.makeModelIndex(discordRow))
    }

    // Keep a session alive across minimization and monitor changes. An active
    // window decides fullscreen. Without focus, prefer any windowed client.
    readonly property int flags: {
        // A JavaScript array model can briefly retain the previous delegate
        // on replacement with an empty array. Never publish that stale row.
        if (fixture !== null &&
                (!fixture?.windows || (Array.isArray(fixture.windows) && !fixture.windows.length))) return 0
        let any = false, here = false, shown = false, windowed = false
        for (let i = 0; i < windows.count; ++i) {
            const w = windows.objectAt(i) as Candidate
            if (!w?.matches) continue
            any = true
            if (!w.local) continue
            here = true
            if (!w.shown) continue
            shown = true
            if (w.current) return 1 | 2 | 4 | 8 | (w.full ? 16 : 0)
            if (!w.full) windowed = true
        }
        return (any ? 1 : 0) | (here ? 2 : 0) | (shown ? 4 : 0) | (shown && !windowed ? 16 : 0)
    }
}
