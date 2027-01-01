// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami

// Keep the layer surface fixed. Only the visible and interactive mask
// follows the panel, so KWin never stretches an old Wayland buffer.
Item {
    id: sheet
    property alias brightText: panel.brightText
    property alias systemMotion: panel.systemMotion
    property bool dismissing: false
    property bool ready: false
    property real reveal: .5
    signal dismissed()
    width: panel.width
    height: panel.maximum

    // Wayland can expose a smaller blur region before Qt has submitted the
    // shortened list. Clip the list first, then publish that exact height.
    property real submittedHeight: -1
    function publishHeight(value: real): void {
        submittedHeight = -1
        panel.height = value
        panel.pendingCommandHeight = -1
    }
    Connections {
        target: sheet.Window.window
        // The animation driver can already be on the next step when the
        // previous buffer swaps. Only publish the height of the sealed frame.
        function onAfterAnimating() { sheet.submittedHeight = panel.pendingCommandHeight }
        function onFrameSwapped() {
            if (sheet.submittedHeight >= 0 && panel.pendingCommandHeight >= 0)
                panel.height = sheet.submittedHeight
            sheet.submittedHeight = -1
        }
    }

    function resizePlate(): void {
        if (dismissing) return
        // Preserve the spring's actual position without exposing an unsubmitted
        // smaller plate if Ctrl+K interrupts the closing frame.
        const position = panel.pendingCommandHeight < 0 ? panel.height : panel.pendingCommandHeight
        const destination = panel.implicitHeight
        if (panel.motion && resize.running && resize.goal === destination) return
        const speed = resize.running ? resize.velocity : 0
        resize.stop()
        if (!panel.motion || position === destination) {
            publishHeight(destination)
            return
        }
        // Kirigami already includes the KDE factor. The profile only gates motion.
        resize.duration = Math.max(1, Math.round(resize.settleMs
            * Kirigami.Units.shortDuration / resize.nominalShortMs))
        resize.goal = destination
        resize.offset = position - destination
        resize.rate = resize.omega * resize.settleMs / resize.duration
        resize.slope = speed + resize.rate * resize.offset
        resize.velocity = speed
        resize.start()
    }

    function transition(): void {
        entrance.stop()
        const target = dismissing ? 0 : 1
        if (!panel.motion || reveal === target) {
            reveal = target
            if (dismissing) dismissed()
            return
        }
        entrance.to = target
        entrance.duration = Math.max(1, Math.round(panel.fade * (dismissing ? .8 : 1)
            * Math.min(1, Math.abs(target - reveal) * (dismissing ? 1 : 2))))
        entrance.easing.type = dismissing ? Easing.InOutSine : Easing.OutCubic
        entrance.start()
    }

    // The host releases keyboard and pointer input before calling this.
    // Keep the last glass bounds stable even if a pending search completes.
    function dismiss(): void {
        if (dismissing) return
        dismissing = true
        resize.stop()
        publishHeight(panel.height)
        transition()
    }
    Connections {
        target: panel.engine
        function onPresented() {
            if (sheet.dismissing) {
                sheet.dismissing = false
                sheet.resizePlate()
                sheet.transition()
            }
            panel.present()
        }
    }
    Component.onCompleted: {
        panel.height = panel.implicitHeight
        ready = true
        transition()
    }
    NumberAnimation {
        id: entrance
        target: sheet
        property: "reveal"
        onFinished: if (sheet.dismissing) sheet.dismissed()
    }
    NumberAnimation {
        id: resize
        // BEGIN measured search-expand
        // check-expand.py · popup-surface / smooth.24 · critical response
        readonly property real omega: 26.17993878908
        readonly property int settleMs: 400
        readonly property int nominalShortMs: 100
        // END measured search-expand
        property real goal
        property real offset
        property real rate
        property real slope
        property real velocity
        property real seconds
        target: resize
        property: "seconds"
        from: 0
        to: duration / 1000
        easing.type: Easing.Linear
        // Analytical critical response. Retarget with the last displayed position
        // and its derivative (dp/s). No second animation on the mask or clip.
        onSecondsChanged: {
            const e = Math.exp(-rate * seconds)
            const displacement = offset + slope * seconds
            velocity = (slope - rate * displacement) * e
            const nextHeight = goal + displacement * e
            if (panel.commandsPainted && nextHeight < panel.height)
                panel.pendingCommandHeight = nextHeight
            else
                sheet.publishHeight(nextHeight)
        }
        onFinished: sheet.publishHeight(goal)
    }
    Main {
        id: panel
        clip: true
        enabled: !sheet.dismissing
        opacity: sheet.reveal
        transform: Translate { y: -6 * (1 - sheet.reveal) }
        onImplicitHeightChanged: if (sheet.ready) sheet.resizePlate()
        onMotionChanged: if (sheet.ready && !motion) {
            sheet.resizePlate()
            sheet.transition()
        }
    }
}
