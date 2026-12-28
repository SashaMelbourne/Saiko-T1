// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQml
import QtCore

// Each host receives only the published visual snapshot. Do not write
// defaults to the file, or depend on a running desktop during sign-in.
QtObject {
    id: optics
    required property url location
    required property string category
    property bool ready: false
    readonly property Settings snapshot: Settings {
        location: optics.location
        category: optics.category
        // value() does not notify bindings when the file opens.
        Component.onCompleted: optics.ready = true
    }
    function setting(key: string, fallback: int): int {
        return ready ? Number(snapshot.value(key, fallback)) : fallback
    }
    readonly property bool optical: !!setting("opticalGlass", 1)
    readonly property real density: (setting("glass", 75) - 60) / 80
    readonly property real depth: setting("glassDepth", 80) / 100
    readonly property real bend: setting("refraction", 90) / 100
    readonly property real frost: setting("glassBlur", 35) / 100
    readonly property real saturation: Math.max(0, Math.min(160, setting("windowSaturation", 120))) / 100
    readonly property real reflections: setting("reflections", 65) / 100
    readonly property bool glint: !!setting("glint", 1)
}
