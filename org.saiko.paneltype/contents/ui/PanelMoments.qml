pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import "Language.js" as Lang

// A real layout slot. The native panel stretches with it and continues to own
// its shadow, blur, accessible controls, clock and weather hit targets.
Item {
    id: pulse
    property var panel
    property var view
    property var settings: ({})
    property bool center: false
    property bool tray: false
    property Item nativeCamera: null
    property bool observe: true
    property color ink: Kirigami.Theme.textColor
    property color accent: Kirigami.Theme.linkColor
    property int textPixels: 13
    readonly property bool smart: center && settings.enabled !== false && settings.smartCenter !== false
    readonly property bool quiet: !!settings.fullscreenGame || ["focus", "cinema", "game"].includes(settings.mode)
    readonly property bool announce: smart && !quiet
    readonly property bool monitor: tray && settings.enabled !== false && settings.privacy !== false
    readonly property var microphoneMonitor: mic.item
    readonly property var cameraMonitor: video.item
    readonly property bool microphone: monitor && !!microphoneMonitor?.recording
    readonly property bool cameraInUse: monitor && !!cameraMonitor?.recording
    readonly property bool camera: cameraInUse && !nativeCamera
    readonly property real duration: Kirigami.Units.longDuration / 200
    property int room: 244
    property string title: ""
    property string symbol: ""
    property string art: ""
    property double now: Date.now() / 1000
    readonly property double deadline: Number(settings.timerEnd ?? 0)
    readonly property int seconds: !smart ? 0 : deadline > 0
        ? Math.max(0, Math.ceil(deadline - now)) : Math.max(0, settings.timerRemaining ?? 0)
    // Timer.restart() briefly toggles running. Keep consecutive titles live
    // so the previous fade cannot clear the new title or collapse its slot.
    readonly property bool activeNotice: announce && title.length > 0
    readonly property bool showTimer: smart && !activeNotice && !settings.fullscreenGame && settings.mode !== "cinema"
    readonly property bool timing: showTimer && seconds > 0
    readonly property bool watchDeadline: showTimer && view?.visible !== false && deadline > 0
    readonly property bool capture: camera || microphone
    readonly property string caption: activeNotice ? title : timing ? timeText(seconds) : ""
    readonly property string hint: capture ?
        (camera && microphone ? Lang.pick("Камера и микрофон используются", "Camera and microphone in use") :
         camera ? Lang.pick("Камера используется", "Camera in use") : Lang.pick("Микрофон используется", "Microphone in use"))
        : (timing ? Lang.pick("Осталось ", "Time left ") : "") + caption
    // 46 = divider and inset (11), artwork (20), gap (6), trailing padding (9).
    // If even a useful elision won't fit, show a centred icon. A genuinely
    // short title should still be legible, regardless of that elision limit.
    readonly property int textWidth: Math.ceil(metrics.implicitWidth)
    readonly property bool iconOnly: room < 46 + Math.min(25, textWidth)
    readonly property real wanted: capture ? (camera && microphone ? 44 : 24)
        : !caption || room < 32 ? 0 : iconOnly ? 32 : Math.min(room, 46 + textWidth)
    property real span: wanted
    readonly property int slot: Math.max(0, Math.round(span))
    width: slot
    height: Math.min(28, parent?.height ?? 28)
    clip: true
    Behavior on span {
        NumberAnimation { duration: Math.round(220*pulse.duration); easing.type: Easing.InOutCubic }
    }
    function timeText(total: int): string {
        const h = Math.floor(total/3600)
        const m = Math.floor(total/60) % 60
        const s = total % 60
        return (h > 0 ? h + ":" : "") + String(m).padStart(2, "0") + ":" + String(s).padStart(2, "0")
    }
    // Respect both neighbour panels, even with asymmetric left/right widths.
    function freeRoom(screen: var, line: real, x: real, w: real, regions: var): int {
        if (!regions?.length || w <= 0) return 244
        let left = 0, right = 0
        // Depending on the Plasma shell the regions can be screen-local or
        // global. Test both spaces on secondary screens, including left of 0.
        for (const global of [false, true]) {
            if (global && (!screen.x && !screen.y || left || right)) break
            const cx = x + (global ? screen.x : 0)
            const cy = line + (global ? screen.y : 0)
            for (const r of regions) {
                if (r.y > cy || r.y + r.height <= cy || r.width <= 0) continue
                if (Math.abs(r.x + r.width - cx) <= 2) left = r.width
                if (Math.abs(r.x - (cx + w)) <= 2) right = r.width
            }
        }
        // Some panel policies reserve the entire line or none of it.
        if (!left && !right) {
            const other = Math.max(0, (screen.width - (w - slot)) / 2 - 450)
            return Math.min(244, Math.floor(other * 2))
        }
        return Math.max(0, Math.min(244, slot + 2 * (Math.min(left, right) - 13)))
    }
    function measure(): void {
        if (!view?.visible || !panel?.screenGeometry?.width || !center) return
        const screen = panel.screenGeometry
        const next = freeRoom(screen, view.y - screen.y + view.height/2, view.x - screen.x,
                              view.width, panel.availableScreenRegion)
        if (Math.abs(next-room) > 3 || (next < 32) !== (room < 32)) room = next
    }
    function notice(text: string, icon: string, cover: string): void {
        if (!announce) return
        const clean = text.replace(/[\s\u202A-\u202E\u2066-\u2069]+/g, " ").trim().slice(0, 180)
        if (!clean) return
        measure()
        title = clean
        symbol = icon
        art = cover
        noticeTimeout.restart()
    }
    onAnnounceChanged: if (!announce) {
        noticeTimeout.stop()
        title = ""
        art = ""
    }
    // Re-read wall time before revealing a paused countdown. The controller
    // owns expiry even if the panel is hidden or displaying a notification.
    function refreshDeadline(): void {
        now = Date.now()/1000
        if (deadline > now) Qt.callLater(measure)
    }
    onWatchDeadlineChanged: if (watchDeadline) refreshDeadline()
    onDeadlineChanged: if (watchDeadline) refreshDeadline()
    Connections {
        target: pulse.view ?? null
        ignoreUnknownSignals: true
        function onScreenChanged() { Qt.callLater(pulse.measure) }
    }
    Connections {
        target: pulse.panel ?? null
        ignoreUnknownSignals: true
        enabled: pulse.smart && !!pulse.caption
        // The native containment notifies availableScreenRegion under the
        // relative name. Retain the plain property for other Plasma hosts.
        function onAvailableRelativeScreenRegionChanged() { reflow.restart() }
        function onAvailableScreenRegionChanged() { reflow.restart() }
        function onScreenGeometryChanged() { reflow.restart() }
    }
    Timer {
        id: reflow
        interval: 180
        onTriggered: if (pulse.caption) pulse.measure()
    }
    Timer {
        id: noticeTimeout
        interval: 3900
        onTriggered: { pulse.title = ""; pulse.art = "" }
    }
    Timer {
        interval: 1000
        repeat: true
        running: pulse.watchDeadline && pulse.deadline > pulse.now
        onTriggered: pulse.now = Date.now()/1000
    }
    // Match the native glyph layout, including fractional last-glyph bearings.
    Text {
        visible: false
        textFormat: Text.PlainText
        id: metrics
        font: label.font
        text: pulse.timing ? (pulse.seconds >= 3600 ? "88:88:88" : "88:88") : pulse.caption
    }
    // Keep source models out of the other panels. Each is optional and an
    // absent Plasma extension cannot disable the remaining event sources.
    component EventFeed: Loader {
        id: feed
        required property string module
        visible: false
        active: pulse.observe && pulse.announce
        source: Qt.resolvedUrl(module + ".qml")
        Connections {
            target: feed.item
            ignoreUnknownSignals: true
            function onNotice(title, icon, art) { pulse.notice(title, icon, art) }
        }
    }
    EventFeed { module: "PanelMedia" }
    EventFeed { module: "PanelDevices" }
    EventFeed { module: "PanelFiles" }
    Loader {
        id: mic
        visible: false
        active: pulse.observe && pulse.monitor
        source: "PanelMicrophone.qml"
    }
    Loader {
        id: video
        visible: false
        active: pulse.observe && pulse.monitor
        source: "PanelCamera.qml"
    }
    // Keep Plasma's camera indicator and its own actions when already in
    // the visible tray. Mark that icon instead of adding a duplicate.
    Rectangle {
        parent: pulse.nativeCamera
        visible: pulse.cameraInUse && !!parent
        z: 8
        width: 5
        height: 5
        radius: 2.5
        x: (parent?.width ?? 5) - 6
        y: 1
        color: pulse.accent
    }
    Row {
        x: 2
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4
        visible: pulse.capture
        component Device: Kirigami.Icon {
            width: 16
            height: 16
            isMask: true
            color: pulse.accent
        }
        Device { visible: pulse.microphone; source: "audio-input-microphone-symbolic" }
        Device { visible: pulse.camera; source: "camera-web-symbolic" }
    }
    Item {
        anchors.fill: parent
        opacity: !pulse.capture && pulse.caption && pulse.span > 24 ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Math.round(140*pulse.duration) } }
        Rectangle {
            visible: !pulse.iconOnly && pulse.slot > 46
            x: 1
            width: 3
            height: 3
            radius: 1.5
            color: pulse.accent
            anchors.verticalCenter: parent.verticalCenter
        }
        Item {
            id: lead
            x: pulse.iconOnly ? (pulse.width - width) / 2 : 11
            height: 20
            width: 20
            anchors.verticalCenter: parent.verticalCenter
            Kirigami.ShadowedImage {
                id: coverImage
                anchors.fill: parent
                source: pulse.activeNotice ? pulse.art : ""
                asynchronous: true
                sourceSize: Qt.size(48, 48)
                fillMode: Image.PreserveAspectCrop
                radius: 4
                visible: status === Image.Ready
            }
            Kirigami.Icon {
                width: 16
                height: 16
                anchors.centerIn: parent
                isMask: true
                color: pulse.ink
                visible: !coverImage.visible
                source: pulse.timing ? "chronometer-symbolic" : pulse.symbol
            }
        }
        Text {
            id: label
            x: lead.x + lead.width + 6
            width: Math.max(0, pulse.width - x - 9)
            visible: !pulse.iconOnly && width >= Math.min(25, pulse.textWidth)
            anchors.verticalCenter: parent.verticalCenter
            font.pixelSize: pulse.textPixels
            font.weight: Font.Medium
            font.features: ({ "tnum": 1 })
            // Hold the glyphs until the fade ends. A new title immediately
            // retakes the binding, even if a mode switch interrupts the fade.
            Binding {
                target: label
                property: "text"
                when: !!pulse.caption || !label.parent?.opacity
                value: pulse.caption
                restoreMode: Binding.RestoreNone
            }
            textFormat: Text.PlainText
            color: pulse.ink
            elide: Text.ElideRight
            maximumLineCount: 1
        }
    }
}
