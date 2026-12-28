pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami

// The calendar and the tray may live on different panels.
QtObject {
    id: root
    required property var clock
    required property var tray
    required property color accent
    property var preferences: ({})
    readonly property Item month: clock?.fullRepresentationItem?.monthView ?? null
    property Binding eventColor: Binding {
        target: root.month ? root.month.Kirigami.Theme : null
        property: "highlightColor"
        when: !!root.month
        value: root.accent
    }

    // A hidden tray icon doesn't necessarily have a GridView delegate.
    // Wait for the applet to register the optional notification module.
    readonly property bool available: tray?.plasmoid?.applets?.some(
        a => a.pluginName === "org.kde.plasma.notifications") ?? false
    property var bridge: null
    onAvailableChanged: if (available && !bridge) Qt.callLater(connectPopups)

    function connectPopups(): void {
        if (!available || bridge) return
        try {
            bridge = Qt.createQmlObject(`import QtQml
                import plasma.applet.org.kde.plasma.notifications as N
                QtObject {
                    readonly property var owner: N.Globals.plasmoid?.containment
                    readonly property var source: N.Globals.popupInstantiator ?? null
                }`, root)
        } catch (error) {
            // Other desktop shells keep their native banners.
        }
    }

    // Multiple trays share one notification service. Only its owner styles it.
    readonly property var popups: available && bridge?.owner === tray?.plasmoid ? bridge?.source : null
    property PanelItems banners: PanelItems {
        id: list
        items: {
            const windows = []
            const count = root.popups?.count ?? 0
            for (let i = 0; i < count; ++i) windows.push(root.popups.objectAt(i))
            return windows
        }
        delegate: PanelBanner { preferences: root.preferences }
        onObjectAdded: (index, item) => {
            const newest = item as PanelBanner
            if (!newest?.passive) return
            for (let i = index - 1; i >= 0; --i) {
                const earlier = list.objectAt(i) as PanelBanner
                if (!newest.repeats(earlier)) continue
                // Keep the visible window in place. Expire the duplicate
                // through Plasma so its normal history policy still applies.
                earlier.bump()
                newest.targetItem.expired()
                break
            }
        }
    }
}
