// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// One visible live row, independent of the file strip. Run a one-second
// clock only after an explicit command. A deadline survives late frames.
Item {
    id: deck
    visible: false
    required property bool copying
    required property bool recent
    required property bool over
    readonly property bool recording: !!capture.item?.recording
    Loader { id: capture; source: "CaptureStatus.qml" }
    property string preferred: ""
    property double deadline: 0
    property int remaining: -1
    property bool paused: false
    readonly property bool countdown: remaining >= 0
    readonly property string timeText: String(Math.floor(remaining/60)).padStart(2, "0")
        + ":" + String(remaining%60).padStart(2, "0")
    readonly property var sources: {
        const events=[]
        if (recording) events.push("capture")
        if (countdown && remaining === 0) events.push("timer")
        if (copying) events.push("kio")
        if (recent) events.push("file")
        if (remaining>0) events.push("timer")
        return events
    }
    readonly property int index: Math.max(0, sources.indexOf(preferred))
    readonly property string active: sources[index] ?? ""
    onSourcesChanged: if (!sources.includes(preferred)) preferred = ""
    onRecordingChanged: if (recording) preferred = ""
    onCopyingChanged: if (copying && !over) preferred = ""
    onRecentChanged: if (recent && !over) preferred = ""
    function cycle(direction: int): void {
        if (sources.length < 2) return
        preferred = sources[(index+direction+sources.length) % sources.length]
    }
    function start(seconds: int): void {
        if (seconds <= 0 || seconds > 86400) return
        deadline = Date.now()+1000*seconds
        paused = false
        remaining = seconds
        preferred = "timer"
    }
    function stop(): void { remaining = -1; paused = false }
    function toggle(): void {
        if (remaining <= 0) { stop(); return }
        if (paused) deadline = Date.now() + remaining*1000
        paused = !paused
    }
    Connections {
        target: fileShelf
        function onTimerRequested(seconds: int) { deck.start(seconds) }
    }
    Timer {
        interval: 1000
        repeat: true
        running: deck.remaining > 0 && !deck.paused
        onTriggered: {
            deck.remaining = Math.max(0,Math.ceil((deck.deadline - Date.now())/1000))
            if (!deck.remaining) deck.preferred = ""
        }
    }
    Timer {
        interval: 12000
        running: deck.remaining === 0 && !deck.over
        onTriggered: deck.stop()
    }
}
