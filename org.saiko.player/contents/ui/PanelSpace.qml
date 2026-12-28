pragma ComponentBehavior: Bound
import QtQuick

// Measure the free interval before the next panel, in logical screen coordinates.
// Re-evaluate after Plasma has laid out both the applets and their host window.
QtObject {
    id: space
    required property var panel
    required property var view
    required property Item player
    readonly property int maximum: 290
    readonly property int gap: 8
    property int limit: maximum
    property int measuredScreenWidth: 0
    property bool midpointKnownFree: false

    function available(screenWidth, line, regions, remaining, windowEnd = remaining) {
        let edge = Infinity
        let beyond = Infinity
        for (const rect of regions) {
            if (rect.width <= 0 || rect.y > line || rect.y + rect.height <= line) continue
            // With no centre panel our own right edge may pass the midpoint.
            // This is still the free interval next to us, not a covered clock.
            if (rect.x <= screenWidth / 2 || Math.abs(rect.x - windowEnd) <= 1) {
                edge = Math.min(edge, rect.x + rect.width)
            } else {
                beyond = Math.min(beyond, rect.x)
            }
        }
        // If a centre panel already overlaps us, infer its opposite edge.
        // A completely occupied line must first shrink to expose a free gap.
        if (!Number.isFinite(edge)) edge = Number.isFinite(beyond) ? screenWidth - beyond : 0
        return Math.max(0, Math.min(maximum, Math.floor(edge - remaining - gap)))
    }

    function measure() {
        if (!panel || !view || view.alignment !== Qt.AlignLeft ||
                panel.pluginName !== "org.kde.panel" || !view.visible || panel.corona?.editMode) {
            limit = maximum
            return
        }
        const screen = panel.screenGeometry
        if (!screen.width || !view.width || view.height > view.width) return
        const host = player.parent?.isAppletContainer ? player.parent : player
        // Hidden applets retain their previous width, but the grid no longer
        // allocates that width or its column gap. Budget the gap in both states.
        const offset = view.x - screen.x
        const end = offset + view.width
        const occupied = host.visible ? end - host.width : end + (host.parent?.columnSpacing ?? 0)
        if (occupied <= 0) return
        const line = view.y - screen.y + view.height / 2
        const middle = screen.width / 2
        const regions = panel.availableScreenRegion
        // Remember an unobstructed midpoint so two edge panels do not jump
        // to an intermediate size when the user changes the output scale.
        if (end <= middle) {
            midpointKnownFree = false
            for (const rect of regions) {
                if (rect.y <= line && rect.y + rect.height > line
                        && rect.x <= middle && rect.x + rect.width > middle) {
                    midpointKnownFree = true
                    break
                }
            }
        }
        if (measuredScreenWidth !== screen.width) {
            measuredScreenWidth = screen.width
            // A large scale jump can put the *entire* centre panel underneath
            // this one. Expose the midpoint once, then use the real regions.
            if (end > middle && !midpointKnownFree && limit > 0) {
                limit = Math.max(0, Math.min(maximum, Math.floor(middle - occupied - gap)))
                settle.restart()
                return
            }
        }
        limit = available(screen.width, line, regions, occupied, end)
    }
    property Timer settle: Timer {
        interval: 36
        running: true
        onTriggered: space.measure()
    }
    property Connections regionEvents: Connections {
        target: space.panel
        function onAvailableRelativeScreenRegionChanged() { space.settle.restart() }
        function onScreenGeometryChanged() { space.settle.restart() }
    }
    property Connections windowEvents: Connections {
        target: space.view
        ignoreUnknownSignals: true
        function onWidthChanged() { space.settle.restart() }
        function onHeightChanged() { space.settle.restart() }
        function onXChanged() { space.settle.restart() }
        function onYChanged() { space.settle.restart() }
        function onAlignmentChanged() { space.settle.restart() }
        function onVisibleChanged() { space.settle.restart() }
    }
}
