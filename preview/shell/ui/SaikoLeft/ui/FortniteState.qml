// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: state
    visible: false
    required property var feed
    property int policy: 1 // Visible while open, or 2 to hide until exit.
    property int focusGrace: 1800
    property int pauseLimit: 60000
    property int manualLimit: 3600000
    property int availableHeight: 420
    property int availableWidth: 212
    property bool backingAvailable: true
    property bool optedIn: false
    property bool surfaceVisible: true
    // Post-session summary shares the existing upper Fortnite glass surface.
    // The local stats collector publishes a stable session id after finalization.
    property var historySnapshot: ({})
    property int historyLimit: 120000
    property int historyWaitLimit: 45000
    readonly property bool historyFits: backingAvailable && availableWidth >= 160
        && availableHeight >= 162
    readonly property bool historyShown: optedIn && surfaceVisible && historyFits
        && !detected && !manual && historyTimer.running
    readonly property bool historyCanToggle: optedIn && historyFits && !detected
    readonly property string historyKey: {
        const v=historySnapshot
        if (!Number.isFinite(v?.seconds) || v.seconds<=0) return ""
        return typeof v.id==="string" && v.id.length ? v.id
            : JSON.stringify([v.ended??"",v.seconds,v.cpu??null,v.gpu??null])
    }
    property string historyStartKey: ""
    property bool observedSession: false
    property bool historyWasPresented: false
    readonly property string historyActionText: historyShown
        ? (russian ? "Скрыть последнюю сессию" : "Hide last session")
        : (russian ? "Fortnite · Последняя сессия" : "Fortnite · Last session")
    onPolicyChanged: if (detected && policy===2) historyWasPresented=false
    function toggleHistory() {
        if (!historyCanToggle) return
        historyPending.stop()
        if (historyTimer.running) { historyTimer.stop(); return }
        if (manual) overrideTimer.stop()
        historyTimer.restart()
    }
    function maybeShowHistory() {
        if (!historyPending.running || detected || !historyKey || historyKey===historyStartKey) return
        historyPending.stop()
        historyTimer.restart()
    }
    onHistoryKeyChanged: maybeShowHistory()
    Timer { id: historyTimer; interval: Math.max(1,state.historyLimit) }
    Timer { id: historyPending; interval: Math.max(1,state.historyWaitLimit) }

    readonly property bool manual: overrideTimer.running
    readonly property bool detected: !!feed?.running
    readonly property bool running: optedIn && (detected || manual)
    readonly property bool fits: backingAvailable && availableHeight >= 54 && availableWidth >= 120
    readonly property string profileText: feed?.profilePhase === "capped"
        ? (russian ? "Предел P-ядер ≤ 4,8 ГГц" : "P-core limit ≤ 4.8 GHz")
        : feed?.profilePhase === "ready" ? (russian ? "Профиль 4,8 ГГц ждёт игру" : "4.8 GHz profile ready")
        : (russian ? "Статус профиля недоступен" : "Profile status unavailable")
    readonly property string actionText: !backingAvailable ? (russian ? "Fortnite · стекло недоступно" : "Fortnite · glass unavailable")
        : !fits ? (russian ? "Fortnite · мало места" : "Fortnite · insufficient room")
        : detected ? (policy === 2 ? (russian ? "Показать панель Fortnite" : "Show Fortnite panel")
                                   : (russian ? "Скрыть панель Fortnite" : "Hide Fortnite panel"))
        : manual ? (russian ? "Скрыть панель Fortnite" : "Hide Fortnite panel")
                 : (russian ? "Показать Fortnite на час" : "Show Fortnite for an hour")
    function togglePanel() {
        if (!fits || !optedIn) return
        historyTimer.stop(); historyPending.stop()
        if (detected) policy = policy === 2 ? 1 : 2
        else manualToggle()
    }
    function manualToggle() {
        if (manual) overrideTimer.stop()
        else if (!detected && optedIn && fits) overrideTimer.start()
    }
    onDetectedChanged: {
        if (!detected) {
            if (observedSession && historyWasPresented && optedIn && policy!==2) {
                historyPending.restart()
                maybeShowHistory()
            }
            observedSession=false
            historyWasPresented=false
            return
        }
        historyTimer.stop(); historyPending.stop()
        observedSession=true
        historyWasPresented=shown
        historyStartKey=historyKey
        // A preview never overrides the real session or contributes time.
        if (manual) {
            overrideTimer.stop()
            resetWindow()
            started=Date.now()
            clock()
        }
    }
    onOptedInChanged: if (!optedIn) { overrideTimer.stop(); historyTimer.stop(); historyPending.stop(); observedSession=false; historyWasPresented=false; resetWindow() }
    Timer { id: overrideTimer; interval: Math.max(1,Math.min(state.manualLimit,3600000)) }
    readonly property bool focused: running && !!feed?.focused
    readonly property bool eligible: running && (manual || !!feed?.serviceOnly || (!!feed?.onOutput && !feed?.fullscreen && !feed?.minimized))
    readonly property bool shown: surfaceVisible && eligible && policy !== 2 && (manual || policy === 1 || focused || grace.running)
                                  && fits
    readonly property bool canWait: shown && availableHeight>=230
    property bool waiting: false
    property double started: 0
    property int minutes: 0
    readonly property real cpu: shown && Number.isFinite(feed?.cpu) ? Math.round(feed.cpu) : NaN
    readonly property real gpu: shown && Number.isFinite(feed?.gpu) ? Math.round(feed.gpu) : NaN
    // Readings.qml uses 85 °C for its attention colour. This is a UI criterion
    // on KDE values, not a sensor alarm, a package limit or proof of throttling.
    // Count actual changes only. A stale or constant rounded value cannot prove persistence.
    component Trend: QtObject {
        property double since: -1
        property double last: -1
        property int count: 0
        property bool raised: false
        property Timer expiry: Timer { interval: 7000; onTriggered: parentTrend.reset() }
        id: parentTrend
        function reset() {
            expiry.stop()
            since = last = -1
            count = 0
            raised = false
        }
        function observe(value, now) {
            if (!Number.isFinite(value) || value < 85 || !Number.isFinite(now)) {
                if (count) reset()
                return
            }
            if (last < 0 || now < last || now - last >= expiry.interval) reset()
            if (since < 0) since = now
            last = now
            count++
            expiry.restart()
            raised = count >= 5 && now - since >= 20000
        }
    }
    Trend { id: cpuTrend }
    Trend { id: gpuTrend }
    readonly property bool cpuHot: cpuTrend.raised
    readonly property bool gpuHot: gpuTrend.raised
    readonly property bool hot: cpuHot || gpuHot
    onHotChanged: if (hot) clearPause()
    readonly property bool russian: Qt.locale().name.startsWith("ru")
    property var tipsFixture: null
    readonly property var cards: advice.cards
    readonly property var tips: advice
    FortniteTipsFeed {
        id: advice
        active: state.waiting && state.canWait && !state.hot
        russian: state.russian
        fixture: state.tipsFixture
    }

    function clock() {
        minutes = started ? Math.max(0, Math.floor((Date.now() - started)/60000)) : 0
    }
    function clearPause() {
        waiting = false
        pause.stop()
    }
    function waitHere() {
        if (!canWait || hot) return
        waiting = true
        pause.restart()
    }
    function resetWindow() {
        policy = 1
        clearPause()
        started = 0
        minutes = 0
        grace.stop()
        cpuTrend.reset(); gpuTrend.reset()
    }
    onRunningChanged: {
        if (running) { started = Date.now(); clock() }
        else resetWindow()
    }
    onCpuChanged: cpuTrend.observe(cpu, Date.now())
    onGpuChanged: gpuTrend.observe(gpu, Date.now())
    onFocusedChanged: {
        if (focused) { grace.stop(); clearPause() }
        else if (eligible && policy === 0) grace.restart()
    }
    onEligibleChanged: if (!eligible) { grace.stop(); clearPause() }
    onCanWaitChanged: if (!canWait) clearPause()
    onShownChanged: {
        if (shown) { clock(); if (detected) historyWasPresented=true }
        else clearPause()
    }
    Timer { id: grace; interval: state.focusGrace }
    Timer { id: pause; interval: state.pauseLimit; onTriggered: state.clearPause() }
    Timer { running: state.shown; interval: 60000; repeat: true; onTriggered: state.clock() }
}
