pragma ComponentBehavior: Bound
import QtQuick

// MPRIS controls just the active player. Never change the system volume as
// a fallback when a browser or another read-only player is selected.
WheelHandler {
    id: wheel
    required property var player
    target: null
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    property real fraction: 0
    onPlayerChanged: fraction = 0
    onEnabledChanged: fraction = 0
    function adjust(angle, pixels, inverted) {
        if (!enabled || !player || player.canControl === false ||
                typeof player.changeVolume !== "function") return false
        const distance = angle ? angle / 120 : pixels / 40
        if (!distance) return false
        // One detent is four percent. Retain fractions on high-resolution wheels.
        fraction += Math.max(-3, Math.min(3, distance)) * (inverted ? -4 : 4)
        const steps = Math.trunc(fraction)
        if (steps !== 0) {
            fraction -= steps
            player.changeVolume(steps / 100, true)
        }
        return true
    }
    onWheel: event => event.accepted = adjust(event.angleDelta.y, event.pixelDelta.y, event.inverted)
}
