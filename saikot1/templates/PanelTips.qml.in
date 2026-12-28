pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import org.kde.plasma.core as PlasmaCore

// Keep native interactive previews (dock thumbnails, calendars, weather).
// Bind only plain labels in the compact portion of this panel.
PanelItems {
    id: tips
    required property var host
    required property var tray
    property Item modeTip: null

    function areas(skipDock: bool): list<QtObject> {
        const found = []
        function add(item) {
            if (item instanceof PlasmaCore.ToolTipArea && !found.includes(item)) found.push(item)
        }
        function parents(item) {
            while (item && item !== tips.host) {
                add(item)
                item = item.parent
            }
        }
        function nested(item, levels) {
            if (!item || !levels) return
            for (const child of item.children) {
                if (child instanceof PlasmaCore.ToolTipArea) add(child)
                else nested(child, levels - 1)
            }
        }
        if (host?.plasmoid) {
            for (const applet of host.plasmoid.applets) {
                if (skipDock && (applet.pluginName === "org.kde.plasma.icontasks"
                        || applet.pluginName === "org.kde.plasma.kickoff")) continue
                const item = host.itemFor(applet)
                // Compact controls can own their own tooltip areas (e.g.
                // pager cells, media transport, workspace or sensor rows).
                // Never traverse a full desktop widget or an expanded popup.
                const compact = item?.compactRepresentationItem
                parents(compact)
                if (compact && item !== tray) nested(compact, 3)
                // The gamepad button is always a single panel control, even
                // though Plasma loads it as a full representation.
                if (applet.pluginName === "org.saiko.gaming") nested(item?.fullRepresentationItem, 3)
            }
        }
        if (tray) {
            add(modeTip)
            for (const child of tray.visibleLayout?.parent?.children ?? []) add(child)
            for (const layout of [tray.visibleLayout, tray.hiddenLayout]) {
                for (const child of layout?.contentItem?.children ?? []) {
                    const delegate = child.item
                    add(delegate)
                    parents(delegate?.iconContainer)
                    // The tray cell and its CompactApplet can both show the same tip.
                    // Keep the frame and gap stable when the pointer crosses the icon.
                    add(delegate?.applet?.compactRepresentationItem?.parent)
                    if (delegate?.itemId === "org.kde.plasma.keyboardlayout") nested(delegate.iconContainer, 5)
                }
            }
        }
        return found
    }
    items: areas(false)

    // Plasma shares one ToolTipDialog. Space its current owner, including a
    // clock or weather applet with its own content. On a mixed panel only
    // launcher and task previews already get their gap from DockPreviews.
    readonly property var spacedAreas: host?.plasmoid?.applets.some(a =>
        a.pluginName === "org.kde.plasma.icontasks") ? areas(true) : items
    readonly property var ownedPopup: {
        for (const area of spacedAreas) {
            const content = area?.mainItem
            const window = content?.Window.window
            if (window && window.mainItem === content && "margin" in window) return window
        }
        return null
    }
    property QtObject spacedPopup: null
    function syncGap(): void { spacedPopup = ownedPopup }
    onOwnedPopupChanged: Qt.callLater(syncGap)
    property Binding gap: Binding {
        target: tips.spacedPopup
        property: "margin"
        when: !!tips.spacedPopup
        value: 10
    }

    delegate: QtObject {
        id: slot
        required property var targetItem
        property bool standard: false
        Component.onCompleted: {
            const original = targetItem?.mainItem
            standard = !original || ("preferredTextWidth" in original && "toolTip" in original)
        }
        readonly property bool clipboard: targetItem?.itemId === "org.kde.plasma.clipboard"
        // A compact applet disables its tooltip on expansion, but Plasma's
        // normal grace period keeps it behind the translucent popup for a beat.
        // Leave other owners of the shared tooltip window undisturbed.
        property Connections expansion: Connections {
            target: slot.targetItem?.plasmoidItem ?? null
            function onExpandedChanged() {
                const area = slot.targetItem
                const tip = area?.mainItem
                if (area?.plasmoidItem?.expanded && tip && tip.Window.window?.mainItem === tip
                        && typeof area.hideImmediately === "function") {
                    area.hideImmediately()
                }
            }
        }
        property Item label: CompactTip {
            heading: slot.standard ? slot.targetItem?.mainText ?? "" : ""
            detail: slot.standard ? slot.targetItem?.subText ?? "" : ""
            format: slot.clipboard ? Text.PlainText : slot.targetItem?.textFormat ?? Text.PlainText
        }
        property Binding content: Binding {
            target: slot.targetItem
            property: "mainItem"
            when: slot.standard && !!slot.targetItem && !slot.targetItem?.image
                && !slot.targetItem?.plasmoidItem?.toolTipItem
            value: slot.label
        }
    }
}
