pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.kde.notificationmanager as NotificationManager
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

// Style native applets. The shell still owns their models, actions and keyboard navigation.
PlasmoidItem {
    id: root
    readonly property PanelMoments pulse: moments.object as PanelMoments
    readonly property int slotWidth: pulse?.slot ?? 0
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    Plasmoid.status: root.slotWidth > 0 ? PlasmaCore.Types.ActiveStatus : PlasmaCore.Types.HiddenStatus
    preferredRepresentation: fullRepresentation
    Layout.preferredWidth: root.slotWidth
    Layout.minimumWidth: root.slotWidth
    Layout.maximumWidth: root.slotWidth
    Layout.maximumHeight: root.slotWidth ? 36 : 0
    Layout.fillHeight: root.slotWidth > 0
    fullRepresentation: Item {}
    toolTipMainText: root.pulse?.hint ?? ""
    toolTipSubText: ""
    toolTipTextFormat: Qt.PlainText
    toolTipItem: CompactTip { heading: root.pulse?.hint ?? "" }

    readonly property int textPx: Math.round(9 / 72 * Screen.pixelDensity * 25.4)
    readonly property var host: {
        let c = parent
        while (c && !(c instanceof ContainmentItem)) c = c.parent
        return c
    }

    function applet(name: string): var {
        if (!host?.plasmoid) return null
        const a = host.plasmoid.applets.find(a => a.pluginName === name)
        return a ? host.itemFor(a) : null
    }

    // The weather applet also has a hidden sizing helper with Text.VerticalFit.
    function compactLabel(container: var, depth: int): var {
        if (!container || !container.children || depth === 0) return null
        for (const child of container.children) {
            if (child instanceof Text && child.fontSizeMode === Text.Fit) return child
            const nested = compactLabel(child, depth - 1)
            if (nested) return nested
        }
        return null
    }

    readonly property var nativeWeather: applet("org.kde.plasma.weather")
    readonly property var saikoWeather: applet("org.saiko.weather")
    readonly property var weather: saikoWeather ?? nativeWeather
    readonly property var tray: applet("org.kde.plasma.systemtray")
    readonly property var keyboard: {
        const grid = tray?.visibleLayout?.contentItem
        if (!grid) return null
        const cell = Array.from(grid.children).find(c =>
            c.model?.Id === "org.kde.plasma.keyboardlayout" || c.item?.itemId === "org.kde.plasma.keyboardlayout")
        return cell?.item ?? null
    }

    component PanelFont: QtObject {
        id: style
        required property var label
        // Match the native size binding so Qt can restore it when the applet moves.
        required property bool usePoints
        property Binding family: Binding {
            target: style.label
            property: "font.family"
            value: "Inter"
            when: !!style.label
        }
        property Binding weight: Binding {
            target: style.label
            property: "font.weight"
            value: 500
            when: !!style.label
        }
        property Binding tabular: Binding {
            target: style.label
            property: "font.features"
            value: ({ "tnum": 1 })
            when: !!style.label && style.label === root.nativeTemperature
        }
        property Binding size: Binding {
            target: style.label
            property: style.usePoints ? "font.pointSize" : "font.pixelSize"
            value: style.usePoints ? Qt.font({pixelSize: root.textPx}).pointSize : root.textPx
            when: !!style.label
        }
    }

    readonly property var nativeTemperature: saikoWeather ? null : compactLabel(nativeWeather?.compactRepresentationItem, 8)
    readonly property var saikoTemperature: compactLabel(saikoWeather?.compactRepresentationItem, 8)
    readonly property var temperature: saikoTemperature ?? nativeTemperature
    // Size the slot for a minus sign, two digits and the unit. This is the
    // native hidden sizing sample, never the live value from the weather service.
    readonly property var sample: {
        const items = temperature?.parent?.children
        return items ? Array.from(items).find(child =>
            child instanceof Text && child.fontSizeMode === Text.VerticalFit && !child.visible) ?? null : null
    }
    Binding {
        target: root.sample
        property: "text"
        when: !!root.sample
        value: "8888 °C"
    }
    readonly property var layoutCode: compactLabel(keyboard, 12)
    readonly property var clock: applet("org.kde.plasma.digitalclock")
    readonly property var calendar: applet("org.kde.plasma.calendar")
    readonly property var dock: applet("org.kde.plasma.icontasks")
    readonly property var launcher: applet("org.kde.plasma.kickoff")
    readonly property var monitor: applet("org.saiko.temps")
    // Keep every original containment and widget in place. The stock
    // panel only presents launcher and tasks while the top bars exist.
    // compactDock is supplied dynamically by contents/config/main.xml.
    readonly property var panelSettings: Plasmoid.configuration
    readonly property bool compactDock: panelSettings?.compactDock ?? false
    // Some Kirigami icons cache a pixmap until the palette changes.
    // Reload it from the current theme even when both palettes use the
    // same text colour. Leave the applet's source and bindings untouched.
    readonly property string iconSet: panelSettings?.iconSet ?? ""
    onIconSetChanged: {
        if (!host?.plasmoid) return
        for (const app of host.plasmoid.applets) {
            if (app.pluginName.startsWith("org.kde.plasma.")) {
                polishIcons(host.itemFor(app))
            }
        }
    }
    function polishIcons(item: Item): void {
        if (!item) return
        if (item instanceof Kirigami.Icon) {
            item.ensurePolished()
            return
        }
        for (const child of item.children) polishIcons(child)
    }

    // Keep the whole button clickable. Only inset the glyph in KDE's
    // Show Desktop applet, using the same optical size as the tray.
    readonly property var desktopIcon: {
        const button = applet("org.kde.plasma.showdesktop")
        if (!button) return null
        const area = Array.from(button.children).find(c => c instanceof MouseArea)
        return area ? Array.from(area.children).find(c => c instanceof Kirigami.Icon) ?? null : null
    }
    Binding {
        target: root.desktopIcon
        property: "anchors.margins"
        when: !!root.desktopIcon?.parent && !root.compactDock
        value: {
            const area = root.desktopIcon?.parent
            return area ? Math.max(0, Math.round((Math.min(area.width,
                area.height) - Kirigami.Units.iconSizes.smallMedium) / 2)) : 0
        }
    }

    // Workspace scripting only sees explicit settings. Read the actual
    // distribution's defaults from the applet instead of assuming a pin list.
    readonly property var stockTasks: {
        const id = panelSettings?.stockTasksId ?? 0
        if (!id) return null
        const task = dock?.plasmoid
        return task?.id === id ? task.configuration : null
    }
    // Let the workspace finish reloading the helper's config before saving
    // the original order. Never re-filter a list after a user has edited it.
    onStockTasksChanged: if (stockTasks) Qt.callLater(filterStockTasks)
    function filterStockTasks(): void {
        const config = stockTasks
        if (!config?.launchers || panelSettings.stockLaunchers) return
        const original = Array.from(config.launchers)
        const filtered = original.filter(pin => pin !== "applications:org.kde.discover.desktop")
        if (filtered.length === original.length || !filtered.length) return
        panelSettings.stockLaunchers = JSON.stringify(original)
        config.launchers = filtered
    }
    component StockItem: Binding {
        required property string plugin
        readonly property var item: root.applet("org.kde.plasma." + plugin)
        target: item?.parent ?? null
        property: "visible"
        value: false
        when: root.compactDock && !!item?.parent
        restoreMode: Binding.RestoreBindingOrValue
    }
    StockItem { plugin: "systemtray" }
    StockItem { plugin: "digitalclock" }
    StockItem { plugin: "marginsseparator" }
    StockItem { plugin: "showdesktop" }
    StockItem { plugin: "pager" }
    // Both weather applets measure their temperature slots in pixels.
    PanelFont { label: root.nativeTemperature; usePoints: false }
    PanelFont { label: root.saikoTemperature; usePoints: false }
    PanelFont { label: root.layoutCode; usePoints: true }

    PanelPreferences { id: shellPrefs }
    // Identify this view without storing a containment id or assuming a panel
    // order. The item stays attached to the window even when Plasma hides the
    // zero-width helper in the panel layout.
    Item {
        id: roleMarker
        objectName: "saikoPanelRole"
        // Logical Plasma association is authoritative. QWindow::screen can
        // temporarily follow a different physical output during DPMS/hotplug.
        readonly property int logicalScreen: root.host?.plasmoid?.screen ?? -1
        readonly property bool personalManaged: root.managedLeft
        visible: false
        parent: root.Window.window?.contentItem ?? null
        readonly property string role: {
            const edge = root.host?.plasmoid?.location
            if (edge === PlasmaCore.Types.BottomEdge && root.dock) return "dock"
            if (edge !== PlasmaCore.Types.TopEdge) return ""
            if (root.tray) return "tray"
            if (root.clock) return "clock"
            if (root.monitor || root.applet("org.saiko.player")) return "status"
            return ""
        }
        // A 0° reading can hide the native compact label. Mirror the observation
        // and KDE's selected unit on the left rail without changing the applet.
        readonly property var compactWeather: root.nativeWeather?.compactRepresentationItem
        readonly property bool hasWeather: root.saikoWeather ? !!root.saikoWeather.reading
            : Number.isFinite(compactWeather?.lastObservation?.temperature)
              || !!compactWeather?.lastObservation?.conditionIcon
              || (!!compactWeather?.showTemperature && !root.nativeWeather?.plasmoid?.configurationRequired)
        readonly property var weatherSymbol: {
            if (!root.saikoWeather) return (weatherStyle.object as PanelWeather)?.iconItem ?? null
            const glyph = root.saikoTemperature?.parent?.children.find(item => !!item.glyph)
            return glyph?.children.find(item => item instanceof Kirigami.Icon) ?? null
        }
        readonly property string weatherIcon: hasWeather ? String(weatherSymbol?.source ?? "") : ""
        readonly property string weatherFallback: hasWeather ? String(weatherSymbol?.fallback ?? "") : ""
        readonly property string weatherText: {
            if (!hasWeather) return ""
            if (root.saikoWeather) return root.saikoWeather.degrees
            if (!compactWeather?.showTemperature) return ""
            return root.nativeTemperature?.text ?? "—"
        }
        function openWeather(): void {
            if (hasWeather && root.weather) root.weather.expanded = !root.weather.expanded
        }
        readonly property var pins: root.dock?.plasmoid?.configuration?.launchers ?? []
        // Let the native task manager persist edits, including activity-specific pins.
        readonly property var pinModel: root.dock?.tasksModel ?? null
        // The sidebar uses the dock's own interactive window delegate and
        // its PipeWire client. Respect Plasma's thumbnail preference.
        readonly property var previewDock: root.dock?.plasmoid?.configuration?.showToolTips ? root.dock : null
        // The native preview must see the same group members as the grid.
        // Apply filters only to the hidden view, without writing its config.
        Binding {
            target: roleMarker.pinModel
            property: "filterByCurrentVirtualDesktop"
            when: !!roleMarker.sideLauncher && !!roleMarker.previewDock && !!target
            value: true
            restoreMode: Binding.RestoreBindingOrValue
        }
        Binding {
            target: roleMarker.pinModel
            property: "filterByActivity"
            when: !!roleMarker.sideLauncher && !!roleMarker.previewDock && !!target
            value: !!roleMarker.pinModel?.activity
            restoreMode: Binding.RestoreBindingOrValue
        }
        // Keep the installed applets, their settings, shortcuts and search.
        // Restore Plasma's placement bindings when the sidebar releases them.
        property Item sideLauncher: null
        readonly property var catalogApplet: root.launcher
        readonly property var catalogPrefs: shellPrefs.values
        readonly property bool logoExpanded: !!sideLauncher && !!launcherLoader.item?.menuVisible
        Loader {
            id: launcherLoader
            active: !!roleMarker.sideLauncher && !!roleMarker.catalogApplet
            source: active ? Qt.resolvedUrl("AppCatalog/Host.qml") : ""
            onLoaded: item.owner = roleMarker
        }
        property Item sideClock: null
        readonly property bool clockPopupOpen: !!root.clock?.expanded || !!root.weather?.expanded
        property Item sideWeather: null
        property Item sideReadings: null
        readonly property bool monitorAvailable: role === "status" && !!root.monitor
        readonly property bool monitorExpanded: monitorAvailable && !!root.monitor?.expanded
        // The applet writes in place. Its next write position marks the oldest
        // sample. Only copy the minute across QML engines in graph mode.
        readonly property list<real> cpuSeries: loadSeries(sideReadings, "cpuHistory")
        readonly property list<real> gpuSeries: loadSeries(sideReadings, "gpuHistory")
        function loadSeries(readings: var, key: string): var {
            if (!monitorAvailable || !readings?.graphs) return []
            const history = root.monitor[key]
            const offset = root.monitor.historyOffset
            if (!history || history.length < 60 || !Number.isInteger(offset)) return []
            const values = new Array(60)
            for (let i = 0; i < 60; ++i) {
                const value = history[(offset + history.length - 60 + i) % history.length]
                values[i] = Number.isFinite(value) ? value : NaN
            }
            return values
        }
        function toggleMonitor(): void {
            if (monitorAvailable && sideReadings?.visible) root.monitor.expanded = !monitorExpanded
        }
        property Item sideNotices: null
        // A hidden icon need not have a GridView delegate. The tray already
        // owns the notification model, read state and the history page.
        readonly property var notices: {
            if (role !== "tray") return null
            const app = root.tray?.plasmoid?.applets?.find(a => a.pluginName === "org.kde.plasma.notifications")
            return app ? root.tray.itemFor(app) : null
        }
        readonly property var trayState: root.tray?.systemTrayState ?? null
        readonly property bool noticesAvailable: !!notices && !!trayState
        readonly property int unread: notices?.unreadCount ?? 0
        readonly property bool quiet: noticesAvailable && NotificationManager.Server.valid && NotificationManager.Server.inhibited
        readonly property bool historyOpen: noticesAvailable && trayState.expanded && trayState.activeApplet === notices
        onHistoryOpenChanged: if (!historyOpen) historyPopup.requested = false
        function toggleHistory(): void {
            if (!noticesAvailable || !sideNotices?.visible) return
            if (historyOpen) {
                trayState.expanded = false
                return
            }
            // Install the anchor before the first Wayland commit. The same
            // popup is reused by every tray page, including the native grid.
            // The RC2 column already anchors the shared window. Only fall
            // back to the row on hosts without this tray binding.
            historyPopup.requested = !sidebar.item?.trayBinding?.stack?.saikoHistoryAnchor
            notices.expanded = true
            if (!historyOpen) historyPopup.requested = false
        }
        function toggleLauncher(): void {
            if (sideLauncher && launcherLoader.status === Loader.Ready && launcherLoader.item) launcherLoader.item.toggle()
            else if (root.launcher) root.launcher.expanded = !root.launcher.expanded
        }
        function toggleCalendar(): void {
            if (root.clock) root.clock.expanded = !root.clock.expanded
        }
        component SidePopup: QtObject {
            id: sidePopup
            required property Item anchorItem
            required property var applet
            property bool requested: true
            property var popup: applet?.fullRepresentationItem?.Window.window ?? null
            readonly property bool attached: requested && !!anchorItem && popup instanceof PlasmaCore.AppletPopup
                && popup.appletInterface === applet
            property Binding anchor: Binding {
                target: sidePopup.attached ? sidePopup.popup : null
                property: "visualParent"
                when: !!target
                value: sidePopup.anchorItem
            }
            property Binding edge: Binding {
                target: sidePopup.attached ? sidePopup.popup : null
                property: "popupDirection"
                when: !!target
                value: Qt.RightEdge
            }
            // Maximized windows can suppress margins and borders on the
            // original panels. Keep the sidebar's detached popups rounded.
            readonly property bool sideMenu: attached && applet === root.launcher
            readonly property bool detached: sideMenu || (attached && (applet === root.monitor || applet === root.tray))
            property Binding menuFrame: Binding {
                target: sidePopup.detached ? sidePopup.popup : null
                property: "removeBorderStrategy"
                when: !!target
                value: PlasmaCore.AppletPopup.AtScreenEdges
                restoreMode: Binding.RestoreBindingOrValue
            }
            property Binding menuGap: Binding {
                target: sidePopup.detached ? sidePopup.popup : null
                property: "margin"
                when: !!target
                // The dock glass extends 6 px beyond the launcher on each side.
                value: (sidePopup.sideMenu ? 6 : 0) + Kirigami.Units.largeSpacing
                restoreMode: Binding.RestoreBindingOrValue
            }
            // Kickoff's header, footer and search field each own a Kirigami
            // color set. Bind only while visible to avoid saving disabled colors.
            readonly property bool lightMenu: sideMenu && popup.visible && shellPrefs.values.theme === "light"
            property Instantiator menuInk: Instantiator {
                model: sidePopup.applet && sidePopup.applet === root.launcher
                    ? [sidePopup.applet.fullRepresentationItem, sidePopup.applet.header,
                       sidePopup.applet.footer, sidePopup.applet.searchField].filter(Boolean) : []
                delegate: Binding {
                    required property QtObject modelData
                    target: modelData.Kirigami.Theme
                    property: "textColor"
                    when: sidePopup.lightMenu
                    value: "#202020"
                    restoreMode: Binding.RestoreBindingOrValue
                }
            }
            property Binding menuHint: Binding {
                target: sidePopup.applet?.searchField ?? null
                property: "placeholderTextColor"
                when: !!target && sidePopup.lightMenu
                value: "#202020"
                restoreMode: Binding.RestoreBindingOrValue
            }
            onAnchorItemChanged: if (!anchorItem && applet !== root.tray && applet?.expanded) applet.expanded = false
        }
        SidePopup { anchorItem: roleMarker.sideLauncher; applet: root.launcher }
        SidePopup { anchorItem: roleMarker.sideClock; applet: root.clock }
        SidePopup { anchorItem: roleMarker.sideWeather; applet: root.weather }
        SidePopup {
            anchorItem: roleMarker.sideReadings?.visible ? roleMarker.sideReadings : null
            applet: root.monitor
        }
        SidePopup {
            id: historyPopup
            requested: false
            applet: root.tray
            popup: root.tray?.hiddenLayout?.Window.window ?? null
            anchorItem: roleMarker.sideNotices?.visible ? roleMarker.sideNotices : null
            onAnchorItemChanged: {
                if (!anchorItem && requested) {
                    requested = false
                    if (roleMarker.historyOpen) roleMarker.trayState.expanded = false
                }
            }
        }
    }

    // Keep only the four Saiko applet hosts and release them for explicit Plasma edit.
    // A cold, disabled, missing or rejected controller leaves every native
    // carrier untouched. The controller takes over only after all views load.
    readonly property bool managedLeft: roleMarker.role !== ""
        && !root.host?.plasmoid?.corona?.editMode
        && shellPrefs.values?.enabled === true
        && shellPrefs.values?.leftAvailable === true
        && shellPrefs.values?.panelLayout === "left"
    Loader {
        id: sidebar
        active: root.managedLeft && roleMarker.role === "tray" && !root.dock
            && !!root.Window.window
        source: "SaikoLeft/Host.qml"
        function attach(controller: var): void {
            controller.preferences = Qt.binding(() => shellPrefs.values)
            controller.outputIndex = Qt.binding(() => root.host?.plasmoid?.screen ?? -1)
        }
        onLoaded: attach(item)
    }
    // One helper per panel. Only construct the delegates owned by the
    // applets on this panel, including after a move in Plasma edit mode.
    Instantiator {
        id: moments
        active: !!root.tray
        delegate: PanelMoments {
            parent: root
            anchors.centerIn: parent
            tray: roleMarker.role === "tray" && !root.host?.plasmoid?.corona?.editMode
            nativeCamera: {
                const cells = root.tray?.visibleLayout?.contentItem?.children
                if (!cells) return null
                const slot = Array.from(cells).find(c => c.item?.visible && c.item.width > 0 &&
                    (c.model?.Id === "org.kde.plasma.cameraindicator" ||
                     c.item.itemId === "org.kde.plasma.cameraindicator"))
                return slot?.item ?? null
            }
            settings: shellPrefs.values
            accent: root.palette.link
        }
    }
    // The native keyboard layout label also owns its ink.
    PanelLight {
        host: root.host
        veil: root.panelSettings?.backdropVeil ?? 101
        preferences: shellPrefs.values
    }
    Instantiator {
        active: !!root.clock || !!root.tray
        delegate: PanelDetails {
            clock: root.clock
            tray: root.tray
            accent: root.palette.link
            preferences: shellPrefs.values
        }
    }
    PanelTips {
        id: tips
        host: root.host
        tray: root.tray
        modeTip: (popups.object as PopupStyle)?.modeSlot.item as Item
    }
    // Anchor the compact tooltip beside the whole stack. Do not move
    // tips belonging to the overflow page or another panel.
    readonly property var sideTip: {
        const popup = tips.spacedPopup
        if (!sidebar.item?.trayBinding?.sidebar || !popup) return null
        return tips.spacedAreas.some(a => a && a.Window.window === root.Window.window &&
            a.mainItem && a.mainItem === popup.mainItem) ? popup : null
    }
    Binding {
        target: root.sideTip
        property: "visualParent"
        when: !!root.sideTip
        value: sidebar.item?.trayBinding?.stack ?? null
        restoreMode: Binding.RestoreBindingOrValue
    }
    Binding {
        target: root.sideTip
        property: "popupDirection"
        when: !!root.sideTip && "popupDirection" in root.sideTip
        value: Qt.RightEdge
        restoreMode: Binding.RestoreBindingOrValue
    }
    PanelPopupMotion { host: root.host }
    Instantiator {
        id: weatherStyle
        active: !!root.nativeWeather
        delegate: PanelWeather { applet: root.nativeWeather; enabled: shellPrefs.values.enabled !== false }
    }
    component CalendarStyle: Instantiator {
        id: style
        required property var applet
        active: !!applet
        delegate: PanelCalendar {
            applet: style.applet
            enabled: shellPrefs.values.enabled !== false
            accent: root.palette.link
        }
    }
    CalendarStyle { applet: root.clock }
    CalendarStyle { applet: root.calendar }
    Instantiator {
        active: !!root.dock
        delegate: DockPreviews { dock: root.dock; launcher: root.launcher }
    }
    Instantiator {
        id: popups
        active: !!root.tray || !!root.launcher
        delegate: PopupStyle {
            tray: root.tray
            traySlack: sidebar.item?.trayBinding?.slack ?? 0
            launcher: root.launcher
            launcherSettings: root.panelSettings
            settings: shellPrefs.values
            accent: root.palette.link
        }
    }
}
