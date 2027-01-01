// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "../Native" as Native
import "../.." as PanelUI
import "ControlMetrics.js" as Metrics
import "SaikoType.js" as T1
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.shell as PlasmaShell
import QtQuick.Layouts
import org.kde.taskmanager as Tasks
import QtQml.Models
import org.kde.kirigami as Kirigami

QtObject {
    id: root
    required property var panel
    required property bool light
    property bool sidebar: false

    // Panel.qml already filters tasks intersecting this screen's panel.
    // Avoid a second TasksModel. A fullscreen application must cover the
    // tray together with the other layer-shell surfaces.
    property var touching: null
    Component.onCompleted: touching = Array.from(panel?.data ?? []).find(i => i instanceof Tasks.TasksModel) ?? null
    component Overlap: QtObject {
        required property var model
        readonly property bool fullscreen: !!model?.IsFullScreen
    }
    property Instantiator coverage: Instantiator {
        active: root.sidebar
        model: root.touching
        delegate: Overlap {}
    }
    readonly property bool monitorWindows: !!touching
    readonly property bool fullscreen: {
        for (let i=0; i<coverage.count; ++i)
            if ((coverage.objectAt(i) as Overlap)?.fullscreen) return true
        return false
    }
    readonly property var host: panel?.containment ?? null
    readonly property var tray: {
        const a = host?.plasmoid?.applets?.find(a => a.pluginName === "org.kde.plasma.systemtray")
        return a ? host.itemFor(a) : null
    }

    // The hidden grid and both routes into history share a right-side anchor.
    // Other pages retain the existing column policy, including the mixer.
    readonly property var trayHelper: {
        const a = host?.plasmoid?.applets?.find(a => a.pluginName === "org.saiko.trayicons")
        return a ? host.itemFor(a) : null
    }
    readonly property var page: tray?.systemTrayState?.activeApplet ?? null
    readonly property bool sidePage: !page ? !(trayHelper?.centerHeight > 0)
        : page.plasmoid?.pluginName === "org.kde.plasma.notifications"
    property rect popupBounds: Qt.rect(0, 0, 0, 0)
    readonly property Item stack: Item {
        parent: root.panel
        x: root.popupBounds.x
        y: root.popupBounds.y
        width: root.popupBounds.width
        height: root.popupBounds.height
        visible: false
        readonly property Item saikoTrayOwner: root.tray
        readonly property bool saikoHistoryAnchor: root.sidebar
    }
    readonly property var nativePopup: tray?.hiddenLayout?.Window.window ?? null
    readonly property var modeSlot: Array.from(tray?.children ?? [])
        .find(item => item instanceof Loader && item.item?.menu instanceof PlasmaCore.AppletPopup) ?? null
    readonly property var modePopup: modeSlot?.item?.menu ?? null
    component Anchor: QtObject {
        id: pin
        required property var window
        readonly property bool attached: root.sidebar && window instanceof PlasmaCore.AppletPopup
        // Match the compact rows of ColumnView. A vertical popup would
        // cover the dock on a short output. Plasma clamps the final frame.
        readonly property bool sidePage: attached && window === root.nativePopup && root.sidePage
        // The native tray is centered inside the reserved column. Its left
        // inset is also the extra distance to clear on the right.
        property Binding gap: Binding {
            target: pin.window
            property: "margin"
            // The same AppletPopup also hosts the centre and native applets.
            // Keep one binding across page changes so an intermediate side
            // page cannot become the saved margin for the next page.
            when: pin.attached && pin.window === root.nativePopup
            value: Kirigami.Units.largeSpacing + (pin.sidePage ? Math.max(0,
                Math.round((root.panel.Window.window?.x ?? 0) - root.panel.Screen.virtualX)) : 0)
            restoreMode: Binding.RestoreBindingOrValue
        }
        readonly property bool beside: attached && (sidePage || root.panel.Screen.height < 512
            || window.height + root.stack.height + 3 * window.margin > root.panel.Screen.height)
        property Binding parentPin: Binding {
            target: pin.window
            property: "visualParent"
            when: pin.attached
            value: root.stack
        }
        property Binding floatPin: Binding {
            target: pin.window
            property: "floating"
            when: pin.attached
            value: true
        }
        property Binding edgePin: Binding {
            target: pin.window
            property: "popupDirection"
            when: pin.attached
            value: pin.beside ? Qt.RightEdge : Qt.TopEdge
        }
        function reposition(): void {
            if (!attached || !window.visible) return
            // A changing mask does not move the tray window. Schedule
            // Plasma's positioning pass and a frame even for static pages.
            if (typeof window.queuePositionUpdate === "function") window.queuePositionUpdate()
            window.update()
        }
    }
    property Anchor trayAnchor: Anchor { window: root.nativePopup }
    property Anchor modeAnchor: Anchor { window: root.modePopup }
    property Connections movement: Connections {
        target: root.panel?.Window.window ?? null
        function onXChanged() { Qt.callLater(root.reposition) }
        function onYChanged() { Qt.callLater(root.reposition) }
        function onScreenChanged() { Qt.callLater(root.reposition) }
    }
    onPopupBoundsChanged: Qt.callLater(root.reposition)
    function reposition(): void {
        trayAnchor.reposition()
        modeAnchor.reposition()
    }
    onSidebarChanged: {
        if (tray?.systemTrayState?.expanded) tray.systemTrayState.expanded = false
        if (modePopup?.visible) modePopup.hide()
    }

    property Binding traySkin: Binding {
        target: root.host?.plasmoid ?? null
        property: "backgroundHints"
        when: root.sidebar && !!target
        value: PlasmaCore.Types.NoBackground
        restoreMode: Binding.RestoreBindingOrValue
    }
    readonly property var visibleGrid: tray?.visibleLayout ?? null
    readonly property Item trayBox: tray?.parent ?? null
    readonly property int iconCount: visibleGrid?.count ?? 0
    property int plateWidth: 183
    // FitContent depends on this very row. Only a fixed panel may supply
    // its width, otherwise returning from a larger display feeds back.
    readonly property bool fixed: panel?.Window.window?.lengthMode === PlasmaShell.Panel.Custom
    readonly property var content: Metrics.content(fixed ? Math.max(1, panel.width - 12) : plateWidth)
    readonly property int modes: modePopup ? 1 : 0
    // 11 px from the centre of a service to its outer ink, 7 px for the
    // up arrow. The mode button counts as a face, the arrow as an endpoint.
    // Prefer four intervals at normal widths. Keep Plasma's existing pin
    // priority and the extra slot for explicit pins or a wide rail.
    readonly property int span: Math.max(23, content.width - 18)
    readonly property bool extraSlot: span >= 5 * 34 || (tray?.plasmoid?.configuration?.shownItems?.length ?? 0) > 3
    readonly property int capacity: Math.min(extraSlot ? 5 : 4, Math.floor(span / 23)) - modes
    // The host passes light=false for the explicit bright-text override.
    readonly property color serviceInk: T1.foreground(light, false)
    // Measure intervals between the actual centres, not the reserved
    // capacity. Neither hover nor opening the popup changes this count.
    readonly property int faces: Math.min(capacity, iconCount) + modes
    readonly property real cell: span / Math.max(1, faces - Number(!expander?.visible))
    readonly property real slack: routed && !faces && expander?.visible ? span : 0
    readonly property Native.TrayModel membership: Native.TrayModel {}
    readonly property var policy: sidebar && visibleGrid?.model && tray?.hiddenModel
        && tray?.plasmoid?.systemTrayModel ? ({
            source: tray.plasmoid.systemTrayModel, limit: capacity,
            pins: tray.plasmoid.configuration.shownItems ?? [],
            freeze: !!tray.systemTrayState?.expanded
        }) : null
    property bool supported: false
    readonly property bool routed: !!policy && supported
    // Applying a policy can reparent applets. Do it outside the binding
    // evaluation that observes Plasma's two proxies.
    onPolicyChanged: Qt.callLater(applyPolicy)
    function applyPolicy(): void {
        supported = !!policy && membership.configure(policy.source,
            PlasmaCore.Types.ActiveStatus, PlasmaCore.Types.PassiveStatus,
            policy.limit, policy.pins, policy.freeze)
    }
    // Keep Plasma's own proxies, delegates, ordering, activation and popups.
    // Leaving the sidebar restores the two original source models.
    property Binding activeItems: Binding {
        target: root.visibleGrid?.model ?? null
        property: "sourceModel"
        when: root.routed
        value: root.membership
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding hiddenItems: Binding {
        target: root.tray?.hiddenModel ?? null
        property: "sourceModel"
        when: root.routed
        value: root.membership
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding pitch: Binding {
        target: root.visibleGrid
        property: "cellWidth"
        when: root.routed
        value: root.cell
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding start: Binding {
        target: root.trayBox?.Layout ?? null
        property: "leftMargin"
        when: root.routed && !!target
        value: Math.max(0, root.content.left - 11)
        restoreMode: Binding.RestoreBindingOrValue
    }
    // On the left rail the last 1–2 logical pixels of Plasma's own arrow
    // can lie outside AppletContainer. Move two pixels of the trailing
    // gutter into the applet, preserving the pitch, origin and glyphs.
    readonly property int arrowInset: routed && expander?.visible ? 2 : 0
    property Binding end: Binding {
        target: root.trayBox?.Layout ?? null
        property: "rightMargin"
        when: root.routed && !!target
        value: Math.max(0, root.content.left - 14) - root.arrowInset
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding trayExtent: Binding {
        target: root.trayBox?.Layout ?? null
        property: "preferredWidth"
        when: root.arrowInset > 0 && !!target
        value: root.content.width + 6 + root.arrowInset
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding arrowGutter: Binding {
        target: root.expander?.Layout ?? null
        property: "rightMargin"
        when: root.arrowInset > 0 && !!target
        value: root.arrowInset
        restoreMode: Binding.RestoreBindingOrValue
    }

    // Plasma centres the icons in cells that may extend into a rounded
    // corner. Only the native MouseArea is inset. Keep the artwork, GridView,
    // keyboard order and the actual click handler in their original places.
    property PanelUI.PanelItems serviceEdges: PanelUI.PanelItems {
        items: root.routed && !!root.visibleGrid?.contentItem
            ? Array.from(root.visibleGrid.contentItem.children).map(c => c.item)
                .filter(i => i && i.iconContainer && !i.inHiddenLayout) : []
        delegate: ServiceEdge {}
    }
    function sceneX(node: Item): real {
        // mapToItem() alone does not subscribe to a later layout pass.
        let x = 0
        for (let item = node; item; item = item.parent) x += item.x
        return x
    }
    component ServiceEdge: QtObject {
        id: edge
        required property var targetItem
        readonly property var area: targetItem ? Array.from(targetItem.children)
            .find(child => child instanceof MouseArea && child.anchors.fill === targetItem) ?? null : null
        readonly property bool bound: root.routed && !!area && !!targetItem?.visible
            && !targetItem.inHiddenLayout && !!targetItem.Window.window
        readonly property real start: bound ? root.sceneX(targetItem) : 0
        // A wide leading cell can extend past its AppletContainer. Plasma's
        // own edge forwarding ends before the outermost part of that cell.
        // Keep the 22 dp minimum and the native extension into free padding.
        readonly property real origin: bound && root.trayBox ? root.sceneX(root.trayBox) : 0
        readonly property real leading: bound
            ? Math.max(0, Math.min(targetItem.width - 22, origin - start)) : 0
        // GridLayout rounds the native mode slot and GridView independently.
        // Settle a half-pixel collision on the same side as the raised button.
        readonly property real cut: bound && root.modeSlot?.visible && root.modePopup
            ? start + targetItem.width - root.sceneX(root.modeSlot) : 0
        property Binding leadingMargin: Binding {
            target: edge.area
            property: "anchors.leftMargin"
            when: edge.leading > 0
            value: edge.leading
            restoreMode: Binding.RestoreBindingOrValue
        }
        property Binding trailingMargin: Binding {
            target: edge.area
            property: "anchors.rightMargin"
            when: edge.cut > .001 && edge.cut <= 1 && edge.targetItem.width - edge.cut >= 22
            value: edge.cut
            restoreMode: Binding.RestoreBindingOrValue
        }
    }



    // The top edge overlap detector still sees the old, horizontal geometry.
    property Binding overlap: Binding {
        target: root.panel
        property: "touchingWindowDirect"
        when: root.sidebar && !!root.panel
        value: false
    }

    // The popup has its own dark scheme. Limit the adaptation to the
    // monochrome controls on the desktop, preserving application and warning icons.
    function findSymbols(node: Item): var {
        const symbols = []
        // During shell shutdown a surviving wrapper can already have
        // lost its children list. Avoid creating an iterator over it.
        const children = node?.children
        for (let i=0; i<(children?.length ?? 0); ++i) {
            const child = children[i]
            if (!child) continue
            if (child instanceof Kirigami.Icon) {
                if (typeof child.source === "string" && (
                    /^(?:sliders|kdeconnect-tray|audio-volume-[a-z-]+)-symbolic$/.test(child.source)
                    || ("arrowAnimationDuration" in node && /^arrow-(up|down)-symbolic$/.test(child.source))))
                    symbols.push(child)
            } else {
                symbols.push(...findSymbols(child))
            }
        }
        return symbols
    }
    // Keep the arrow bindings alive when apps enter or leave the tray.
    readonly property var expander: Array.from(visibleGrid?.parent?.children ?? [])
        .find(item => item instanceof PlasmaCore.ToolTipArea && "arrowAnimationDuration" in item) ?? null
    // The original Plasma tray still belongs to a horizontal panel.
    // Ask its native tooltip for space beside the arrow on the left layout.
    property Binding expanderHintEdge: Binding {
        target: root.expander
        property: "location"
        when: root.sidebar && !!root.expander
        value: PlasmaCore.Types.LeftEdge
        restoreMode: Binding.RestoreBindingOrValue
    }

    property PanelUI.PanelItems symbols: PanelUI.PanelItems {
        items: root.sidebar ? root.findSymbols(root.panel) : []
        delegate: SymbolStyle {}
    }
    component SymbolStyle: QtObject {
        id: symbol
        required property var targetItem
        readonly property bool arrow: !!targetItem?.parent && "arrowAnimationDuration" in targetItem.parent
        readonly property bool adaptInk: root.sidebar && !!targetItem

        // Plasma crossfades two icons and animates their rotation. Invert
        // both axes together so the closed bottom tray points upwards.
        property Binding invertArrow: Binding {
            target: symbol.targetItem
            property: "scale"
            when: root.sidebar && symbol.arrow
            value: -1
            restoreMode: Binding.RestoreBindingOrValue
        }
        property Binding mask: Binding {
            target: symbol.targetItem
            property: "isMask"
            when: symbol.adaptInk
            value: true
            restoreMode: Binding.RestoreBindingOrValue
        }
        property Binding ink: Binding {
            target: symbol.targetItem
            property: "color"
            when: symbol.adaptInk
            value: root.serviceInk
            restoreMode: Binding.RestoreBindingOrValue
        }
    }
}
