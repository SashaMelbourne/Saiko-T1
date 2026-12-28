pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import org.kde.kirigami as Kirigami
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
            value: "Noto Sans"
            when: !!style.label
        }
        property Binding weight: Binding {
            target: style.label
            property: "font.weight"
            value: 500
            when: !!style.label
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
    // KDE Weather uses pixels. Saiko T1 Weather sets its digit font in points.
    PanelFont { label: root.nativeTemperature; usePoints: false }
    PanelFont { label: root.saikoTemperature; usePoints: true }
    PanelFont { label: root.layoutCode; usePoints: true }

    PanelPreferences { id: shellPrefs }
    // One helper per panel. Only construct the delegates owned by the
    // applets on this panel, including after a move in Plasma edit mode.
    Instantiator {
        id: moments
        active: !!root.clock || !!root.tray
        delegate: PanelMoments {
            parent: root
            anchors.centerIn: parent
            panel: root.host?.plasmoid ?? null
            view: root.Window.window
            center: clockStyle.active && !!root.clock && !root.tray &&
                (clockStyle.paired || panel?.applets?.every(a =>
                    ["org.kde.plasma.panelspacer", "org.kde.plasma.digitalclock", "org.saiko.paneltype"].includes(a.pluginName)))
            tray: clockStyle.active && !!root.tray
            nativeCamera: {
                const cells = root.tray?.visibleLayout?.contentItem?.children
                if (!cells) return null
                const slot = Array.from(cells).find(c => c.item?.visible && c.item.width > 0 &&
                    (c.model?.Id === "org.kde.plasma.cameraindicator" ||
                     c.item.itemId === "org.kde.plasma.cameraindicator"))
                return slot?.item ?? null
            }
            settings: shellPrefs.values
            ink: root.palette.windowText
            accent: root.palette.link
            textPixels: root.textPx
        }
    }
    PanelCenter {
        id: clockStyle
        host: root.host
        extensionWidth: root.slotWidth
        clock: root.clock
        weather: root.weather
        temperature: root.temperature
        accent: root.palette.link
    }
    Binding {
        target: root.layoutCode
        property: "color"
        when: !!root.layoutCode
        value: root.palette.windowText
    }
    PanelLight { host: root.host; veil: root.panelSettings?.backdropVeil ?? 101; preferences: shellPrefs.values }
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
        host: root.host
        tray: root.tray
        modeTip: (popups.object as PopupStyle)?.modeSlot.item as Item
    }
    PanelPopupMotion { host: root.host }
    Instantiator {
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
        delegate: DockStartup {
            dock: root.dock
            settings: shellPrefs.values
            editing: !!root.host?.plasmoid?.corona?.editMode
        }
    }
    Instantiator {
        active: !!root.dock
        delegate: DockPreviews { dock: root.dock; launcher: root.launcher }
    }
    Instantiator {
        id: popups
        active: !!root.tray || !!root.launcher
        delegate: PopupStyle {
            tray: root.tray
            launcher: root.launcher
            launcherSettings: root.panelSettings
            settings: shellPrefs.values
            accent: root.palette.link
        }
    }
}
