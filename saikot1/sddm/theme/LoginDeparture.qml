// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick

// Only the greeter's success signal starts this timeline. The session is
// never held open for it. A failure immediately restores the idle bindings.
QtObject {
    id: exitMotion
    required property real viewportHeight
    required property int motion
    property bool leaving: false
    readonly property int duration: Math.round(420 * Math.max(0, Math.min(150, motion)) / 100)
    property real progress: 0
    readonly property NumberAnimation timeline: NumberAnimation {
        target: exitMotion
        property: "progress"
        from: 0
        to: 1
        duration: exitMotion.duration
        easing.type: Easing.Linear
    }
    onLeavingChanged: {
        timeline.stop()
        if (leaving && duration > 0) timeline.start()
        else progress = leaving ? 1 : 0
    }

    function fade(t: real): real {
        const x = Math.min(1, Math.max(0, t))
        return 1 - x * x * (3 - 2 * x)
    }
    // Both halves clear together in 210 ms. The background keeps settling
    // independently, without a hold or a callback into the login manager.
    readonly property real travel: 1 - Math.pow(1 - Math.min(1, progress * 1.8), 2)
    readonly property real clockY: -Math.min(112, viewportHeight * .084) * travel
    readonly property real formY: Math.min(94, viewportHeight * .072) * travel
    readonly property real formAlpha: fade(progress * 2)
    readonly property real clockAlpha: formAlpha
    readonly property real pendingAlpha: 1 - fade((progress - .5) / .23)
    readonly property real shadeAlpha: fade(progress)
}
