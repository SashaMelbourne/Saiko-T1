// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick

// Disabling a Behavior does not cancel the running transition. Keep the
// current value for reversals, but snap immediately on hide or motion zero.
NumberAnimation {
    id: fade
    required property real level
    property real value: 1
    property bool ready: false
    target: fade
    property: "value"
    easing.type: Easing.OutCubic

    function settle(): void {
        stop()
        value = level
    }
    Component.onCompleted: {
        settle()
        ready = true
    }
    onDurationChanged: if (!duration && ready) settle()
    onLevelChanged: {
        if (!ready) return
        stop()
        if (!duration || level === value) {
            value = level
            return
        }
        from = value
        to = level
        start()
    }
}
