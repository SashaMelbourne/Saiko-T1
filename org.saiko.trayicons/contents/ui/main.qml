pragma ComponentBehavior: Bound
import QtQuick
import "Routes.js" as Routes
import QtQuick.Layouts
import QtQml.Models
import org.kde.plasma.workspace.dbus as DBus
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid

PlasmoidItem {
    id: root
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    Plasmoid.status: PlasmaCore.Types.HiddenStatus
    preferredRepresentation: fullRepresentation
    Layout.minimumWidth: 0
    Layout.maximumWidth: 0
    Layout.preferredWidth: 0
    Layout.minimumHeight: 0
    Layout.maximumHeight: 0
    Layout.preferredHeight: 0
    fullRepresentation: Item {}

    // Listen only to the tray in this panel. Do not retain items when a delegate is replaced.
    readonly property var tray: {
        let c = root.parent
        while (c && !(c instanceof ContainmentItem)) c = c.parent
        return ownTray(c)
    }
    function ownTray(panel) {
        if (!panel?.plasmoid) return null
        const trayApplet = panel.plasmoid.applets.find(a => a.pluginName === "org.kde.plasma.systemtray")
        return trayApplet ? panel.itemFor(trayApplet) : null
    }
    // Load independently: a missing optional module must never disable the
    // original status-notifier icon routing or block the stock tray.
    readonly property int centerHeight: center.controller?.centerHeight ?? 0
    Loader {
        id: center
        readonly property var controller: item
        active: !!root.tray && themeProbe.status === Kirigami.Icon.Ready
        source: "CenterHost.qml"
        onLoaded: controller.tray = Qt.binding(() => root.tray)
    }
    Kirigami.Icon {
        id: themeProbe
        visible: false
        width: 22
        height: 22
        source: "saikot1chatgpt-symbolic"
    }
    // Epic uses a non-unique SNI id and puts the product name only in the
    // last field of the tooltip. Ask just this item for that one property.
    function epicTooltip(model) {
        if (model?.itemType !== "StatusNotifier" || model.Id !== "main-tray") return null
        const src = model.DataEngineSource || ""
        const slash = src.indexOf("/")
        if (slash < 1) return null
        return DBus.SessionBus.asyncCall({
            service: src.slice(0, slash), path: src.slice(slash),
            iface: "org.freedesktop.DBus.Properties", member: "Get",
            arguments: ["org.kde.StatusNotifierItem", "ToolTip"]
        })
    }
    function replacement(model, epicName) {
        if (!model || model.itemType !== "StatusNotifier") return ""
        if (model.status === PlasmaCore.Types.NeedsAttentionStatus ||
            model.status === PlasmaCore.Types.RequiresAttentionStatus) return ""
        if (model.OverlayIconName) return ""
        return Routes.match(model.Id, model.IconName, model.Title || model.ToolTipTitle, epicName)
    }

    // Keep a single owner of each binding. GridView rebuilds its children as apps
    // arrive. Destroying bindings when that happens can restore an old pixmap
    // AFTER the new item was already themed.
    function slotsIn(grid) {
        if (!grid?.contentItem) return []
        return Array.from(grid.contentItem.children)
            .map(cell => cell.item)
            .filter(slot => slot?.model?.itemType === "StatusNotifier")
    }
    readonly property var slots: slotsIn(tray?.visibleLayout).concat(slotsIn(tray?.hiddenLayout))
    readonly property var epicSlot: slots.find(slot => slot?.model?.Id === "main-tray") ?? null
    readonly property var epic: epicSlot?.model ?? null
    readonly property var reply: epicTooltip(epic)
    readonly property string extra: reply?.isFinished && !reply.isError ? String(reply.value?.[3] ?? "") : ""
    readonly property string epicTitle: Routes.epicTooltipTitle(epic, extra)
    Binding {
        target: root.epicSlot
        property: "mainText"
        value: root.epicTitle
        when: !!root.epicSlot?.inVisibleLayout && root.epicTitle.length > 0
        restoreMode: Binding.RestoreBindingOrValue
    }
    readonly property var icons: {
        const results = {}
        for (const slot of slots) {
            const id = root.replacement(slot?.model, slot === epicSlot ? extra : "")
            if (!id || !slot?.iconContainer) continue
            const glyph = Array.from(slot.iconContainer.children).find(c => c instanceof Kirigami.Icon)
            if (glyph) results[id] = glyph
        }
        return results
    }
    Instantiator {
        model: Routes.drawings
        delegate: Binding {
            required property string modelData
            readonly property var glyph: root.icons[modelData] ?? null
            target: glyph
            property: "source"
            value: modelData
            when: glyph !== null && themeProbe.status === Kirigami.Icon.Ready
            restoreMode: Binding.RestoreBindingOrValue
        }
    }
}
