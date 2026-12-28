// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import QtQuick.Window
import QtQuick.Templates as T
import QtCore
import SaikoT1.Runner 1.0
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import org.kde.layershell as Shell
import "qrc:/qt/qml/org/kde/plasma/extras" as Native

Native.SearchField {
    id: field
    // Only the KRunner query row has the history list. Keep any unrelated
    // search field loaded by a runner completely native.
    readonly property var host: Qt.application.name === "krunner" && "activeListView" in field ? Window.window : null
    readonly property var surface: host ? host.Shell.Window : null
    readonly property int rowHeight: Math.max(48, Math.ceil(Kirigami.Theme.defaultFont.pixelSize * 2.35))
    property string variant: ""
    readonly property bool saikot1: variant !== "" && !!host && !!plate && !!surface
    readonly property int fieldWidth: Math.min(666, Math.max(100, Screen.width - 118))
    readonly property var plate: host?.contentItem?.children.find(item =>
        item !== host.mainItem && item.children?.[0] instanceof KSvg.FrameSvgItem)?.children[0] ?? null
    readonly property var magnifier: children.find(i => i instanceof Kirigami.Icon && i.source === "search") ?? null
    readonly property var arrow: children.find(i => i instanceof Kirigami.Icon && i.source === "expand") ?? null
    readonly property var clearButton: _rightActionsRow.children.find(i =>
        i instanceof T.ToolButton && i.icon.name.startsWith("edit-clear-locationbar")) ?? null

    // The same 24-unit grid and rounded terminals as the Saiko T1 glyphs.
    // Leave the native hit target, shortcut, tooltip and accessible name intact.
    component Glyph: Shape {
        id: glyph
        preferredRendererType: Shape.CurveRenderer
        required property string drawing
        property real weight: 1.9
        width: 24
        height: 24
        ShapePath {
            strokeColor: field.color
            strokeWidth: glyph.weight
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: glyph.drawing }
        }
    }
    Glyph {
        visible: field.saikot1 && !!field.magnifier
        anchors.centerIn: field.magnifier
        drawing: "M16.85 10.1a6.95 6.95 0 1 1-13.9 0 6.95 6.95 0 1 1 13.9 0Z M15 15.2 21 21.2"
        opacity: 0.88
    }
    Glyph {
        parent: field.clearButton ?? field
        visible: field.saikot1 && !!field.clearButton
        anchors.centerIn: parent
        drawing: "M20.65 12a8.65 8.65 0 1 1-17.3 0 8.65 8.65 0 1 1 17.3 0Z M9.1 9.1l5.8 5.8 M9.1 14.9l5.8-5.8"
        weight: 1.65
        opacity: field.clearButton?.hovered ? 1 : 0.68
    }
    Binding { target: field.magnifier; property: "opacity"; value: 0; when: field.saikot1 && !!field.magnifier }
    Binding { target: field.clearButton?.contentItem ?? null; property: "opacity"; value: 0; when: field.saikot1 && !!field.clearButton?.contentItem }
    // Centre the native button on the end cap. The action row then reserves
    // the same extra space for text and the busy indicator.
    Binding {
        target: field.clearButton
        property: "Layout.rightMargin"
        when: field.saikot1 && !!field.clearButton
        value: when ? Math.max(0, Math.round(field.rowHeight / 2 + field.host.topPadding
            - field.host.rightPadding - field._rightActionsRow.anchors.rightMargin
            - field.clearButton.implicitHeight / 2)) : 0
    }

    function button(name) {
        return parent?.children.find(i => i instanceof T.ToolButton && i.icon.name === name) ?? null
    }
    readonly property var help: button("question")
    readonly property var configure: button("configure")
    readonly property var pin: button("window-pin") ?? button("window-unpin")

    Settings {
        id: profile
        location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/kdeglobals"
        category: "KDE"
    }

    // Animate the requested layout height so the Wayland surface, its glass
    // and the hit area share one size throughout a change in result count.
    readonly property var pane: saikot1 ? host.mainItem?.children.find(item =>
        item instanceof T.ScrollView && item.visible) ?? null : null
    readonly property int gap: Kirigami.Units.smallSpacing
    readonly property int natural: pane ? Math.max(0, Math.ceil(Math.min(
        pane.implicitHeight, pane.Layout.maximumHeight))) : 0
    readonly property int goal: {
        if (!pane || natural <= 0) return 0
        // Keep the search row centered. Long lists scroll above the dock.
        const space = Math.max(0, Math.floor((Screen.height - rowHeight - 24) / 2) - 60 - gap)
        const step = Math.round(pane.contentItem?.currentItem?.height ?? 0)
        const limit = step > 0 && step <= space ? Math.floor(space / step) * step : space
        return gap + Math.min(natural, limit)
    }
    property int extent: goal
    Behavior on extent {
        enabled: field.saikot1 && field.host.visible && Kirigami.Units.longDuration > 1
        NumberAnimation {
            duration: Math.round(Kirigami.Units.longDuration * (field.goal > field.extent ? 0.9 : 0.7))
            easing.type: Easing.InOutSine
        }
    }
    Binding { target: field.pane; property: "Layout.topMargin"; value: Math.min(field.gap, field.extent); when: !!field.pane }
    Binding {
        target: field.pane
        property: "Layout.preferredHeight"
        value: Math.max(0, Math.min(field.goal, field.extent) - field.gap)
        when: !!field.pane
    }

    // A partially revealed list is temporarily scrollable. Keep that
    // transient thumb out of the animation, then return to native scrolling.
    readonly property bool resizing: !!pane && extent !== goal
    readonly property var thumb: pane?.T.ScrollBar.vertical ?? null
    Binding {
        target: field.thumb
        property: "policy"
        value: T.ScrollBar.AlwaysOff
        when: field.resizing && !!field.thumb && field.natural + field.gap <= field.goal
    }
    Binding { target: field.thumb; property: "opacity"; value: 0; when: field.resizing && !!field.thumb }

    // Fade each delegate as its row clears the bottom edge.
    Instantiator {
        active: field.resizing
        model: field.resizing ? field.pane.contentItem.contentItem.children : []
        delegate: Binding {
            required property var modelData
            target: modelData
            property: "opacity"
            when: field.resizing && !!modelData
            value: {
                if (!field.pane || !modelData) return 1
                const list = field.pane.contentItem
                const shown = (list.height + list.contentY - modelData.y) / Math.max(1, modelData.height)
                return Math.max(0, Math.min(1, (shown - 0.48) / 0.52))
            }
        }
    }

    // A view with no matches is hidden immediately by KRunner. Reserve the
    // trailing space while it contracts, without retaining old results.
    Item {
        parent: field.host?.mainItem ?? null
        visible: field.saikot1 && implicitHeight > 0
        implicitHeight: Math.max(0, field.extent - field.goal)
    }

    RunnerMotion { id: motion }
    function prepare() {
        if (!saikot1) return
        // The SearchField is completed before KRunner attaches its window.
        if (previousBorders < 0) {
            previousBorders = host.borders
            previousMargin = surface.margins.top
            nativeRow = Qt.size(host.mainItem.implicitWidth, host.mainItem.implicitHeight)
        }
        motion.prepare(host, fieldWidth + 34, rowHeight + 24)
    }
    onSaikot1Changed: prepare()
    property int previousBorders: -1
    property int previousMargin: 0
    property size nativeRow
    function refresh() {
        profile.sync()
        const theme = motion.globalTheme() || profile.value("LookAndFeelPackage", "")
        const name = theme === "org.saiko.t1.dark" ? "dark"
                   : theme === "org.saiko.t1.light" ? "light" : ""
        variant = name
        if (!name && previousBorders >= 0 && host && surface) {
            host.borders = previousBorders
            surface.anchors = Shell.Window.AnchorTop
            surface.margins.top = previousMargin
            motion.restore(host, !(previousBorders & Qt.TopEdge),
                           Qt.size(nativeRow.width + host.leftPadding + host.rightPadding,
                                   nativeRow.height + host.topPadding + host.bottomPadding))
            previousBorders = -1
        }
    }
    readonly property bool expanded: extent > 0
    onExpandedChanged: position()
    function position() {
        if (!saikot1 || !host || !surface || !Screen.height) return
        // Qt can still report the previous screen when the surface maps.
        // KWin centers it on the active output without a top anchor. Pin
        // the search row only while the result list extends below it.
        const align = expanded ? Shell.Window.AnchorTop : Shell.Window.AnchorNone
        if (surface.anchors !== align) surface.anchors = align
        const base = Math.round((Screen.height - rowHeight - host.topPadding - host.bottomPadding) / 2)
        const top = expanded ? Math.max(0, base) : 0
        if (surface.margins.top !== top) surface.margins.top = top
    }
    Component.onCompleted: { refresh(); position() }
    Screen.onHeightChanged: position()
    onSurfaceChanged: position()
    Connections {
        target: field.host
        function onVisibleChanged() {
            if (field.host.visible) {
                field.refresh()
                field.prepare()
                field.position()
                Qt.callLater(field.shape)
            }
        }
        function onActiveChanged() { if (field.host.active) Qt.callLater(field.shape) }
        function onHeightChanged() { field.position() }
        function onScreenChanged() { field.position() }
    }
    Connections {
        target: field.surface
        function onAnchorsChanged() { field.position() }
        function onMarginsChanged() { if (field.host?.visible) field.position() }
    }
    // Plasma draws the rectangular dialog shadow separately. Clear only
    // that shadow, then restore all four SVG edges on the actual blur mask.
    KSvg.Svg {
        imagePath: "dialogs/background"
        onRepaintNeeded: Qt.callLater(field.shape)
    }
    function shape() {
        if (saikot1 && host.visible && plate) {
            host.borders = 0
            plate.enabledBorders = KSvg.FrameSvg.AllBorders
        }
    }
    Binding { target: field.surface; property: "exclusionZone"; value: -1; when: field.saikot1 && !!field.surface }
    Binding { target: field; property: "font.pixelSize"; value: Math.max(21, Kirigami.Theme.defaultFont.pixelSize + 6); when: field.saikot1 }
    Binding { target: field; property: "Layout.preferredHeight"; value: field.rowHeight; when: field.saikot1 }
    Binding { target: field.background; property: "opacity"; value: 0; when: field.saikot1 && !!field.background }
    Binding { target: field; property: "Layout.minimumWidth"; value: field.fieldWidth; when: field.saikot1 }
    Binding { target: field; property: "Layout.maximumWidth"; value: field.fieldWidth; when: field.saikot1 }
    Binding { target: field.plate; property: "imagePath"; value: decodeURIComponent(Qt.resolvedUrl(field.variant + ".svg").toString().slice(7)); when: field.saikot1 }
    Binding { target: field.help; property: "visible"; value: false; when: field.saikot1 && !!field.help }
    Binding { target: field.configure; property: "visible"; value: false; when: field.saikot1 && !!field.configure }
    Binding { target: field.pin; property: "visible"; value: false; when: field.saikot1 && !!field.pin }
    Binding { target: field.arrow; property: "visible"; value: false; when: field.saikot1 && !!field.arrow }
    Binding { target: field.magnifier; property: "implicitWidth"; value: 24; when: field.saikot1 && !!field.magnifier }
    Binding { target: field.magnifier; property: "implicitHeight"; value: 24; when: field.saikot1 && !!field.magnifier }
}
