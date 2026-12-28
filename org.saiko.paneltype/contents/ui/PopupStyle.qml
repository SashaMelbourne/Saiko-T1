pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import org.kde.ksvg as KSvg
import QtQuick.Window
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import "Language.js" as Lang

QtObject {
    id: root
    required property var tray
    required property var launcher
    property var settings: ({})
    property color accent: Kirigami.Theme.linkColor
    readonly property color ink: Kirigami.Theme.textColor.hslLightness > 0.5 ? "#ffffff" : "#000000"
    readonly property var grid: tray?.hiddenLayout ?? null
    readonly property var trayPopup: grid?.Window.window ?? null
    readonly property var expandedView: trayPopup?.mainItem ?? null
    readonly property bool inGrid: !!grid && !tray?.systemTrayState?.activeApplet
    readonly property var indicator: tray ? Array.from(tray.children).find(c =>
        typeof c.updateHighlightedItem === "function" && "highlightedItem" in c) ?? null : null

    // The top tray slide would crop the header at the panel edge. Tag only
    // this AppletPopup, retaining the native, localized name for accessibility.
    readonly property string trayName: tray?.plasmoid?.title ?? ""
    readonly property bool isTopTrayPopup: trayPopup instanceof PlasmaCore.AppletPopup
        && trayPopup.visualParent === tray && trayName.length > 0
        && tray?.plasmoid?.location === PlasmaCore.Types.TopEdge
    property Binding traySlide: Binding {
        target: root.trayPopup
        property: "animated"
        when: root.isTopTrayPopup
        value: false
    }
    property Binding trayTitle: Binding {
        target: root.trayPopup
        property: "title"
        when: root.isTopTrayPopup
        value: root.trayName + " · Saiko T1"
    }

    // The arrow is the visible row's own tooltip area. Keep icon tooltips
    // intact, but do not cover the open popup's header with the close hint.
    readonly property var expander: Array.from(tray?.visibleLayout?.parent?.children ?? [])
        .find(item => item instanceof PlasmaCore.ToolTipArea) ?? null
    readonly property bool trayExpanded: !!tray?.systemTrayState?.expanded
    onTrayExpandedChanged: {
        if (trayExpanded && expander?.containsMouse) expander.hideImmediately()
    }
    property Binding expanderHint: Binding {
        target: root.expander
        property: "active"
        when: !!root.expander && root.trayExpanded
        value: false
    }

    // Plasma expands the current tray item by the panel's full margins.
    // On a floating bar this paints outside the end cap. Reuse the compact
    // controls' material, leaving the tray in charge of all input and icons.
    readonly property var trayPanel: {
        let item = tray?.parent
        while (item && item.plasmoid?.pluginName !== "org.kde.panel") item = item.parent
        return item ?? null
    }
    readonly property bool compactTray: !!indicator && !!trayPanel
        && tray?.plasmoid?.location === PlasmaCore.Types.TopEdge
        && tray.vertical === false && tray.oneRowOrColumn === true
        && !trayPanel.plasmoid.corona?.editMode && trayPanel.height >= 30
        && !!tray.visibleLayout?.contentItem && tray.visibleLayout.cellWidth >= 22
    property Binding hideWideStrip: Binding {
        target: root.indicator
        property: "visible"
        when: !!root.indicator && (root.inGrid || root.compactTray)
        value: false
    }
    // Keep every face the same size. On a dedicated tray strip place the
    // first and last centres half a face from the panel's inner edge.
    readonly property int trayHighlightWidth: 28
    readonly property var trayRow: tray?.visibleLayout?.parent ?? null
    readonly property bool dedicatedTray: compactTray && trayRow instanceof GridLayout
        && !!trayPanel?.plasmoid?.applets?.every(a => ["org.kde.plasma.systemtray",
            "org.saiko.trayicons", "org.saiko.paneltype"].includes(a.pluginName))
    readonly property real trayPitch: tray?.visibleLayout?.cellWidth ?? 0
    readonly property real endInset: (trayHighlightWidth - trayPitch) / 2
    readonly property real halfGap: expander?.visible ? (trayPitch - expander.implicitWidth) / 2 : 0
    // The hidden panel helper occupies a trailing layout gap even when
    // the tray itself is reversed. Account for it once, on that side.
    readonly property real helperGap: Kirigami.Units.smallSpacing
    readonly property bool reverseTray: !!tray?.LayoutMirroring.enabled
    // A fixed cell between the variable icon grid and the native arrow.
    // Keep it outside the model so it cannot be sorted or overflow.
    readonly property real modeWidth: modeSlot.item ? trayPitch : 0
    property Loader modeSlot: Loader {
        parent: root.tray
        active: root.dedicatedTray && !!root.settings.enabled && !!root.settings.modeOptions?.length
        width: root.trayPitch
        height: parent?.height ?? 0
        z: 5
        x: {
            const row = root.trayRow
            const arrow = root.expander
            if (!row) return 0
            if (!arrow?.visible) return row.x + (root.reverseTray ? -width : row.width)
            return row.x + arrow.x + (arrow.width - width) / 2 + (root.reverseTray ? width : -width)
        }
        sourceComponent: PanelModes {
            settings: root.settings
            accent: root.accent
            panelId: String(root.trayPanel?.plasmoid.id ?? "")
            trayOpen: root.trayExpanded
            onDismissTray: if (root.trayExpanded) root.tray.systemTrayState.expanded = false
        }
    }
    property Binding trayMinimum: Binding {
        target: root.tray ? root.tray.Layout : null
        property: "minimumWidth"
        value: Math.max(0, (root.tray?.visibleLayout?.implicitWidth ?? 0)
            + (root.expander?.visible ? root.trayPitch : 0) + root.modeWidth + 2 * root.endInset - root.helperGap)
        when: root.dedicatedTray
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding arrowSpacing: Binding {
        target: root.trayRow
        property: "columnSpacing"
        value: root.halfGap + (root.expander?.visible ? root.modeWidth : 0)
        when: root.dedicatedTray
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding gridStart: Binding {
        target: root.trayRow
        property: "anchors.leftMargin"
        value: root.endInset - (root.reverseTray ? root.helperGap : 0)
        when: root.dedicatedTray
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding gridEnd: Binding {
        target: root.trayRow
        property: "anchors.rightMargin"
        value: root.endInset + root.halfGap - (root.reverseTray ? 0 : root.helperGap)
            + (!root.expander?.visible ? root.modeWidth : 0)
        when: root.dedicatedTray
        restoreMode: Binding.RestoreBindingOrValue
    }
    component TrayFeedback: PanelHighlight {
        id: feedback
        required property var targetItem
        readonly property bool arrow: targetItem === root.expander
        readonly property bool opened: root.trayExpanded && (arrow && root.inGrid
            || root.indicator?.highlightedItem === targetItem)
        readonly property bool over: !!targetItem?.containsMouse
        parent: root.compactTray && targetItem && !targetItem.inHiddenLayout ? targetItem : null
        anchors.centerIn: parent
        z: -1
        enabled: false
        centerOnIcon: true
        width: root.trayHighlightWidth
        height: Math.max(0, Math.min(implicitHeight, (root.trayPanel?.height ?? 10) - 10))
        pressed: opened && over
        opacity: parent && parent.enabled && (over || opened) ? 1 : 0
        // On light glass the extra active-icon effect turns #202020 into
        // #555555. The surface already provides the hover cue. Preserve
        // native sources, disabled icons, attention overlays and layouts.
        readonly property var glyph: {
            if (!over || !parent || arrow || !targetItem?.enabled || root.ink.r > 0.5
                    || targetItem.itemId === "org.kde.plasma.keyboardlayout") return null
            const model = targetItem.model
            if (model?.OverlayIconName || model?.status === PlasmaCore.Types.NeedsAttentionStatus
                    || model?.status === PlasmaCore.Types.RequiresAttentionStatus) return null
            const compact = targetItem.applet?.compactRepresentationItem ?? targetItem.iconContainer
            if (compact instanceof Kirigami.Icon) return compact
            return Array.from(compact?.children ?? []).find(c => c instanceof Kirigami.Icon) ?? null
        }
        property Binding tone: Binding {
            target: feedback.glyph
            property: "active"
            value: false
            when: !!feedback.glyph?.enabled
            restoreMode: Binding.RestoreBindingOrValue
        }
    }
    property TrayFeedback arrowFeedback: TrayFeedback { targetItem: root.expander }
    property PanelItems itemFeedback: PanelItems {
        items: root.compactTray ? Array.from(root.tray.visibleLayout.contentItem.children)
            .map(cell => cell.item).filter(item => item && item.iconContainer && !item.inHiddenLayout) : []
        delegate: TrayFeedback {}
    }
    readonly property int rowHeight: Math.max(50, (grid?.delegateHeight ?? 39) + 8)
    readonly property int columns: Math.max(1, grid?.columns ?? 2)
    readonly property var trayHelper: {
        const applet = trayPanel?.plasmoid?.applets?.find(a => a.pluginName === "org.saiko.trayicons")
        return applet ? trayPanel.itemFor(applet) : null
    }
    readonly property int gridHeight: trayHelper?.centerHeight ||
        (60 + rowHeight * Math.max(1, Math.min(7, Math.ceil((grid?.count ?? 0) / columns))))
    property Binding cellSize: Binding {
        target: root.grid
        property: "cellHeight"
        when: !!root.grid
        value: root.rowHeight
    }
    property Binding minimum: Binding {
        target: root.expandedView ? root.expandedView.Layout : null
        property: "minimumHeight"
        value: root.gridHeight
        when: !!root.expandedView && root.inGrid
    }
    property Binding maximum: Binding {
        target: root.expandedView ? root.expandedView.Layout : null
        property: "maximumHeight"
        value: root.gridHeight
        when: !!root.expandedView && root.inGrid
    }

    // The visible panel and the hidden grid reuse the same item loader.
    // Bind only the grid's live delegates and restore sizes on movement.
    property PanelItems trayCells: PanelItems {
        items: root.grid?.contentItem ? Array.from(root.grid.contentItem.children)
            .filter(cell => cell instanceof Loader) : []
        delegate: QtObject {
            id: trayCell
            required property var targetItem
            // Plasma can replace the delegate list during startup. Wait for old
            // bindings to restore the previous values before styling the new list.
            property bool ready: false
            Component.onCompleted: Qt.callLater(activate)
            function activate(): void { ready = true }
            readonly property var delegateItem: targetItem?.item ?? null
            readonly property var icon: delegateItem?.inHiddenLayout ? delegateItem.iconContainer : null
            readonly property var row: icon?.parent ?? null
            readonly property var label: row ? Array.from(row.children).find(
                child => child instanceof T.Label) ?? null : null
            property Binding widthHint: Binding {
                target: trayCell.icon ? trayCell.icon.Layout : null
                property: "preferredWidth"
                when: trayCell.ready && !!trayCell.icon
                value: 22
            }
            property Binding heightHint: Binding {
                target: trayCell.icon ? trayCell.icon.Layout : null
                property: "preferredHeight"
                when: trayCell.ready && !!trayCell.icon
                value: 22
            }
            property Binding inset: Binding {
                target: trayCell.icon ? trayCell.icon.Layout : null
                property: "leftMargin"
                when: trayCell.ready && !!trayCell.icon
                value: 4
            }
            property Binding gap: Binding {
                target: trayCell.row
                property: "spacing"
                when: trayCell.ready && !!trayCell.label
                value: 9
            }
            property Binding typography: Binding {
                target: trayCell.label
                property: "font"
                when: trayCell.ready && !!trayCell.label
                value: Qt.font({family: "Inter", pointSize: Math.max(11,
                    Kirigami.Theme.defaultFont.pointSize), weight: 500})
            }
        }
    }

    // Draw selection on each footer tab. ListView's moving highlight stretches
    // while tabs change width. Keep its positioning and keyboard logic intact.
    readonly property var footerTabs: launcher?.footer?.tabBar ?? null
    readonly property var footerMark: footerTabs?.contentItem?.highlightItem ?? null
    property Binding hideTabStrip: Binding {
        target: root.footerMark
        property: "opacity"
        when: !!root.footerMark
        value: 0
    }
    readonly property var actions: launcher?.footer?.leaveButtons ?? null
    // Footer already reserves a gap between the tabs and action group.
    // Avoid a second copy of this gap pushing actions into the overflow menu.
    property Binding tabPad: Binding {
        target: root.footerTabs
        property: root.footerTabs?.mirrored ? "leftPadding" : "rightPadding"
        when: !!root.footerTabs
        value: 0
    }
    property Binding actionGap: Binding {
        target: root.actions
        property: "spacing"
        when: !!root.actions
        value: 4
    }

    property Instantiator footerButtons: Instantiator {
        model: {
            const buttons = Array.from(root.footerTabs?.contentChildren ?? [])
            if (root.actions) {
                for (const child of root.actions.children) {
                    if (child instanceof T.ToolButton) buttons.push(child)
                    else if (child instanceof RowLayout)
                        for (const button of child.children)
                            if (button instanceof T.ToolButton) buttons.push(button)
                }
            }
            return buttons
        }
        delegate: QtObject {
            id: control
            required property var modelData
            // Plasma can replace the delegate list during startup. Wait for old
            // bindings to restore the previous values before styling the new list.
            property bool ready: false
            Component.onCompleted: Qt.callLater(activate)
            function activate(): void { ready = true }
            // Kirigami otherwise snaps a 19 px box down to a 16 px drawing.
            readonly property var glyph: {
                const view = modelData?.contentItem
                if (!view) return null
                if (view.iconItem) return view.iconItem
                for (const child of view.children) {
                    if (child instanceof Kirigami.Icon) return child
                    for (const part of child.children)
                        if (part instanceof Kirigami.Icon) return part
                }
                return null
            }
            property Binding exactSize: Binding {
                target: control.glyph
                property: "roundToIconSize"
                when: control.ready && !!control.glyph
                value: false
            }
            property Binding iconWidth: Binding {
                target: control.modelData
                when: control.ready && !!control.modelData
                property: "icon.width"
                value: 19
            }
            property Binding iconHeight: Binding {
                target: control.modelData
                when: control.ready && !!control.modelData
                property: "icon.height"
                value: 19
            }
            property Binding typography: Binding {
                target: control.modelData
                when: control.ready && !!control.modelData
                property: "font"
                value: Qt.font({family: "Inter", pointSize: Math.max(10,
                    Kirigami.Theme.defaultFont.pointSize), weight: 500})
            }
            property Binding spacing: Binding {
                target: control.modelData
                when: control.ready && !!control.modelData
                property: "spacing"
                value: 5
            }
            readonly property int inset: modelData instanceof T.TabButton ? 13 : 7
            property Binding textLeft: Binding {
                target: control.modelData
                when: control.ready && !!control.modelData
                property: "leftPadding"
                value: control.inset
            }
            property Binding textRight: Binding {
                target: control.modelData
                when: control.ready && !!control.modelData
                property: "rightPadding"
                value: control.inset
            }
            property Binding hitArea: Binding {
                target: control.modelData ? control.modelData.Layout : null
                property: "minimumHeight"
                when: control.ready && control.modelData instanceof T.ToolButton
                value: 32
            }
            // One state layer for tabs, direct actions and the overflow button.
            // HoverHandler leaves mouse clicks and keyboard traversal to Plasma.
            property Binding hideDefault: Binding {
                target: control.modelData?.background ?? null
                property: "visible"
                when: control.ready && control.modelData instanceof T.ToolButton
                      && !!control.modelData?.background && !control.modelData.visualFocus
                value: false
            }
            property Rectangle feedback: Rectangle {
                id: surface
                readonly property var button: control.modelData
                readonly property bool isTab: button instanceof T.TabButton
                // The native button can release its handler before this delegate.
                readonly property bool over: !!button && (button.hovered || !!hover?.hovered)
                parent: button
                anchors.centerIn: parent
                width: Math.max(0, (button?.width ?? 0) - (isTab ? 6 : 0))
                height: Math.min(button?.height ?? 0, 32)
                radius: Math.min(height / 2, 8)
                z: -0.5
                color: root.ink
                opacity: !control.ready || !button?.enabled ? 0
                    : button.down ? 0.21
                    : button.checked ? (over ? 0.175 : 0.135)
                    : over ? 0.085 : 0
                Behavior on opacity { NumberAnimation { duration: Math.min(80, Kirigami.Units.shortDuration); easing.type: Easing.OutCubic } }
                HoverHandler { id: hover; parent: surface.button; blocking: false }
            }
        }
    }

    // Leave the native model, categories, drag interactions and search intact.
    readonly property var menu: launcher?.fullRepresentationItem ?? null
    // Suppress the native slide hint only for Kickoff. A distinct accessible
    // title lets the compositor identify this menu without guessing by size.
    readonly property var menuWindow: menu?.Window.window ?? null
    readonly property bool isLauncherPopup: menuWindow?.objectName === "popupWindow"
        && "animated" in menuWindow
    property Binding launcherSlide: Binding {
        target: root.menuWindow
        property: "animated"
        when: root.isLauncherPopup
        value: false
    }
    property Binding launcherTitle: Binding {
        target: root.menuWindow
        property: "title"
        when: root.isLauncherPopup
        value: Lang.pick("Cachy · Приложения", "Cachy · Applications")
    }
    // Let larger fonts use Kickoff's natural width before it elides search
    // or folds all session actions into one button. On smaller outputs keep
    // room for the popup frame and the floating panel's edge clearance.
    // Older installs have no recorded ID. Never widen a custom-size menu.
    readonly property bool fitMenuWidth: managedLauncher || (launcherSettings?.managedLauncherId ?? 0) === 0
    readonly property int menuWidthLimit: (launcher?.screenGeometry?.width ?? 0) - 2 * (10 + 12)
    readonly property int naturalMenuWidth: Math.ceil(menu?.implicitWidth ?? 0)
    property Binding menuMaximumWidth: Binding {
        target: root.menu ? root.menu.Layout : null
        property: "maximumWidth"
        when: !!root.menu && root.fitMenuWidth && root.menuWidthLimit > 0
        value: root.menuWidthLimit
    }
    property Binding menuMinimumWidth: Binding {
        target: root.menu ? root.menu.Layout : null
        property: "minimumWidth"
        when: !!root.menu
        value: !root.fitMenuWidth || root.menuWidthLimit <= 0 ? 590
            : Math.min(root.menuWidthLimit, Kirigami.Theme.defaultFont.pointSize > 10
                ? Math.max(590, root.naturalMenuWidth) : 590)
    }
    // AppletPopup takes its size hints from the full representation. Only
    // constrain a launcher whose original dimensions the installer recognised.
    property var launcherSettings: null
    readonly property bool managedLauncher: !!launcher && launcherSettings?.managedLauncherId > 0
        && launcherSettings.managedLauncherId === launcher.plasmoid?.id
    readonly property int menuHeightLimit: Math.floor((launcher?.availableScreenRect?.height ?? 0)
        - (menuWindow?.topPadding ?? 0) - (menuWindow?.bottomPadding ?? 0)) - 1
    readonly property bool limitMenuHeight: managedLauncher && !!menu && menuHeightLimit >= 330
        && menuHeightLimit < Math.max(454, Math.ceil(menu.implicitHeight))
    property Binding menuMaximumHeight: Binding {
        target: root.menu ? root.menu.Layout : null
        property: "maximumHeight"
        when: root.limitMenuHeight
        value: root.menuHeightLimit
    }
    property Binding menuMinimumHeight: Binding {
        target: root.menu ? root.menu.Layout : null
        property: "minimumHeight"
        when: !!root.menu
        value: root.limitMenuHeight ? Math.min(454, root.menuHeightLimit) : 454
    }
    // Plasma saves the client size on hide. Remember only an unchanged
    // automatic size, leaving a manually resized launcher under user control.
    property Connections rememberLauncher: Connections {
        id: record
        // -2 observes the change in frame padding for a custom size. This
        // does not opt a manually sized menu into the height constraint.
        readonly property var trackedWindow: root.isLauncherPopup
            && (root.managedLauncher || root.launcherSettings?.managedLauncherId === -2) ? root.menuWindow : null
        target: trackedWindow
        property var atOpen: null
        function clientSize() {
            const w = trackedWindow
            return Qt.size(Math.round(w.width - w.leftPadding - w.rightPadding),
                           Math.round(w.height - w.topPadding - w.bottomPadding))
        }
        function rememberOpening(): void {
            if (trackedWindow?.visible) atOpen = clientSize()
        }
        // The layout can still change by two pixels after visibleChanged.
        // Observe just the first frame and disconnect as soon as it settles.
        property Connections firstFrame: Connections {
            target: record.trackedWindow?.visible && !record.atOpen ? record.trackedWindow : null
            function onAfterAnimating(): void { Qt.callLater(record.rememberOpening) }
        }
        function onVisibleChanged(): void {
            if (trackedWindow?.visible) {
                atOpen = null
            } else if (trackedWindow && atOpen) {
                const end = clientSize()
                if (end.width !== atOpen.width || end.height !== atOpen.height) {
                    root.launcherSettings.managedLauncherId = -1
                } else {
                    root.launcherSettings.managedLauncherWidth = end.width
                    root.launcherSettings.managedLauncherHeight = end.height
                }
                atOpen = null
            }
        }
    }
    // Retain full click areas. Plasma otherwise dims category highlights to 60%.
    readonly property var sidebar: launcher?.sideBar?.view?.contentItem ?? null
    readonly property var list: launcher?.contentArea?.view?.contentItem ?? null
    // Keep Plasma's native text margins, caret and input handlers. The field
    // uses a single translucent fill, including when it gains keyboard focus.
    readonly property var query: launcher?.searchField ?? null
    property Binding queryFrame: Binding {
        target: root.query?.background ?? null
        property: "opacity"
        when: !!root.query?.background
        value: 0
    }
    property Rectangle queryFill: Rectangle {
        parent: root.query
        anchors.fill: parent
        z: -1
        border.width: 0
        radius: 8
        readonly property bool light: (root.query?.color ?? root.ink).hslLightness < .5
        color: light ? "#ffffff" : "#000000"
        opacity: (light ? .18 : 0.21)
                 + (root.query?.hovered ? 0.016 : 0)
                 + (root.query?.activeFocus ? 0.008 : 0)
    }
    // Kickoff reserves two lines for every title. Keep its grid pitch and
    // full hit box, but share unused line height equally above and below.
    property PanelItems favorites: PanelItems {
        items: root.launcher?.contentArea?.objectName === "favoritesGridView" && root.list
            ? Array.from(root.list.children).filter(row => row instanceof T.ItemDelegate
                && row.contentItem instanceof ColumnLayout && row.dragIconItem) : []
        delegate: QtObject {
            id: tile
            required property var targetItem
            readonly property var label: Array.from(targetItem?.contentItem?.children ?? [])
                .find(item => item instanceof T.Label) ?? null
            readonly property bool ready: !!label && !!targetItem?.view?.cellHeight
            readonly property real inset: ready ? Math.max(0,
                (targetItem.view.cellHeight - targetItem.contentItem.implicitHeight) / 2) : 0
            property Binding titleHeight: Binding {
                target: tile.label
                property: "Layout.preferredHeight"
                when: tile.ready
                value: tile.label?.implicitHeight ?? 0
            }
            property Binding top: Binding {
                target: tile.targetItem
                property: "topPadding"
                when: tile.ready
                value: Math.floor(tile.inset)
            }
            property Binding bottom: Binding {
                target: tile.targetItem
                property: "bottomPadding"
                when: tile.ready
                value: Math.ceil(tile.inset)
            }
        }
    }
    // Restrict the search cue to Kickoff's empty results placeholder.
    // Kirigami still owns the translated text, position and focus.
    readonly property var emptySearchIcon: {
        const page = launcher?.contentArea
        if (page?.objectName !== "searchView" || page.view?.count !== 0) return null
        for (const child of page.view.children) {
            const message = child.item
            if (message?.iconName === "edit-none")
                return Array.from(message.children).find(c => c instanceof Kirigami.Icon) ?? null
        }
        return null
    }
    property Binding searchSymbol: Binding {
        target: root.emptySearchIcon
        property: "source"
        when: !!root.emptySearchIcon
        value: "edit-find-symbolic"
    }
    property Binding searchWidth: Binding {
        target: root.emptySearchIcon?.Layout ?? null
        property: "preferredWidth"
        when: !!root.emptySearchIcon
        value: 48
    }
    property Binding searchHeight: Binding {
        target: root.emptySearchIcon?.Layout ?? null
        property: "preferredHeight"
        when: !!root.emptySearchIcon
        value: 48
    }
    property PanelItems categories: PanelItems {
        items: root.sidebar ? Array.from(root.sidebar.children).filter(
            row => row.isCategoryListItem && !row.isSeparator && row.background) : []
        delegate: QtObject {
            id: category
            required property var targetItem
            // The sidebar fills incrementally. Let outgoing delegates restore
            // their bindings before the new ones own the same highlight.
            property bool ready: false
            function activate(): void {
                // Checking for "active" inside Binding.when would make it
                // depend on the very property that it sets.
                ready = !!row?.background && "active" in row.background
            }
            Component.onCompleted: Qt.callLater(activate)
            readonly property var row: targetItem
            // Use the actual offset: Plasma can load the frame margins after
            // the list has positioned its content.
            readonly property int inset: 12
            readonly property real rowStart: (row?.x ?? 0) - (row?.view?.contentX ?? 0)
            readonly property real rowEnd: (row?.view?.width ?? row?.width ?? 0)
                - rowStart - (row?.width ?? 0)
            property Binding fullStrength: Binding {
                target: category.row?.background ?? null
                property: "active"
                when: category.ready && !!category.row?.background
                value: true
            }
            property Binding leftInset: Binding {
                target: category.row?.background ?? null
                property: "anchors.leftMargin"
                when: category.ready && !!category.row?.background
                value: category.inset - category.rowStart
            }
            property Binding rightInset: Binding {
                target: category.row?.background ?? null
                property: "anchors.rightMargin"
                when: category.ready && !!category.row?.background
                value: category.inset - category.rowEnd
            }
        }
    }

    // Match the logical stroke in QMenu. The fractional pixel gets its own
    // opacity so scrolling cannot round otherwise equal lines to different widths.
    function findLine(item: var, depth: int): var {
        if (!item || depth < 0) return null
        if (item instanceof KSvg.SvgItem && item.svg?.imagePath === "widgets/line") return item
        for (const child of item.children) {
            const found = findLine(child, depth - 1)
            if (found) return found
        }
        return null
    }
    readonly property var columnRule: {
        let node = launcher?.sideBar ?? null
        for (let i=0; node && i<6; i++,node=node.parent) {
            if ("preferredSideBarWidth" in node) {
                return Array.from(node.children).find(c => c instanceof KSvg.SvgItem &&
                    c.svg?.imagePath === "widgets/line") ?? null
            }
        }
        return null
    }
    property Instantiator dividers: Instantiator {
        model: {
            const rules = root.columnRule ? [root.columnRule] : []
            for (const box of [root.sidebar, root.list]) {
                if (!box) continue
                for (const row of box.children) {
                    if (row.isSeparator || "section" in row) {
                        const line = root.findLine(row, 5)
                        if (line) rules.push(line)
                    }
                }
            }
            return rules
        }
        delegate: Rectangle {
            id: divider
            required property var modelData
            parent: modelData ?? null
            readonly property bool vertical: modelData === root.columnRule
            // Wayland can report scale 2 on Screen for a 1.25x window.
            // Draw against the popup's backing store, including on screen moves.
            readonly property real density: Window.window?.devicePixelRatio ?? Screen.devicePixelRatio
            readonly property real pixels: 1 * density
            readonly property int solid: Math.floor(pixels)
            width: vertical ? solid : (parent?.width ?? 0)
            height: vertical ? (parent?.height ?? 0) : solid
            transform: Scale {
                xScale: divider.vertical ? 1 / divider.density : 1
                yScale: divider.vertical ? 1 : 1 / divider.density
            }
            Rectangle {
                x: divider.vertical ? divider.solid : 0
                y: divider.vertical ? 0 : divider.solid
                width: divider.vertical ? 1 : divider.width
                height: divider.vertical ? divider.height : 1
                color: divider.color
                opacity: divider.pixels - divider.solid
                visible: opacity > 0
                antialiasing: false
            }
            color: root.ink
            opacity: 0.105
            antialiasing: false
            enabled: false
            Component.onCompleted: {
                if (modelData) modelData.elementId = "saikot1-spacer"
            }
            Component.onDestruction: {
                if (modelData && modelData.elementId === "saikot1-spacer")
                    modelData.elementId = vertical ? "vertical-line" : "horizontal-line"
            }
        }
    }
}
