pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic as Basic
import QtQuick.Shapes as Shapes
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import org.kde.plasma.components as PC3
import "Language.js" as Lang
import "MaterialInk.js" as Material
import "SaikoLeft/ui/SaikoType.js" as Type

// Keep Plasma's popup, selectable rich text, actions, timeout and swipe handler.
// Bind only a recognised notification delegate. Jobs keep their native controls.
Item {
    id: banner
    required property var targetItem
    property var preferences: ({})
    readonly property var model: targetItem?.modelInterface ?? null
    readonly property var card: Array.from(targetItem?.mainItem?.children ?? [])
        .find(item => item instanceof T.SwipeDelegate && item.contentItem?.modelInterface === model) ?? null
    readonly property var grid: card?.contentItem ?? null
    readonly property var header: Array.from(grid?.children ?? [])
        .find(item => item instanceof T.Control && item.contentItem?.modelInterface === model
              && "closeButtonTooltip" in item.contentItem) ?? null
    readonly property var summary: Array.from(grid?.children ?? [])
        .find(item => item.modelInterface === model && "metrics" in item) ?? null
    readonly property var message: Array.from(grid?.children ?? [])
        .find(item => item.children[0] instanceof T.ScrollView) ?? null
    readonly property var progress: {
        for (const part of grid?.children ?? []) {
            if (part.implicitHeight !== 2) continue
            for (const rect of part.children) {
                if (rect instanceof Rectangle && "completionFraction" in rect) return rect
            }
        }
        return null
    }
    // Plasma keeps the native action delegates, labels, order and input.
    // Unknown, reply, file, history and job layouts keep their own skin.
    readonly property var actionRow: dockGlass
        && !!model && !model.hasReplyAction
        && grid.footer instanceof T.StackView && grid.footer.modelInterface === model
        && grid.footer.currentItem instanceof RowLayout ? grid.footer.currentItem : null
    function actionCaption(button: var): var {
        const layout = button?.contentItem?.children[0]
        if (!(layout instanceof GridLayout)) return null
        return Array.from(layout.children).find(child => child instanceof T.Label) ?? null
    }
    readonly property var actionButtons: {
        const count = model?.actionNames?.length ?? 0
        if (!actionRow || count < 1 || count > 3 || model.actionLabels?.length !== count) return []
        const items = Array.from(actionRow.children)
        const spacer = items[0]
        if (actionRow.spacing || !spacer || spacer instanceof T.Control || spacer.children.length || spacer.implicitWidth
            || spacer.implicitHeight || !spacer.Layout.fillWidth || !spacer.Layout.fillHeight
            || items.length !== count + 2 || !items.some(item => item instanceof Repeater)) return []
        // Avoid unbounded vertical growth on malformed or paragraph-length actions.
        if (Array.from(model.actionLabels).some(s => !s || s.length > 96 || s.split(/\r\n|[\r\n\u2028\u2029]/).length > 3)) return []
        const buttons = items.filter(item => item instanceof T.ToolButton)
        return buttons.length === count && buttons.every((button, i) => button.background
            && button.actionName === model.actionNames[i] && actionCaption(button)) ? buttons : []
    }
    readonly property bool compactActions: actionButtons.length > 0
    Binding {
        target: banner.grid?.footer?.parent instanceof Loader ? banner.grid.footer.parent.Layout : null
        property: "topMargin"
        when: banner.compactActions && !!target
        value: 8
    }
    // Collapse only the empty filler. Leave visibility and traversal native.
    Binding {
        target: banner.actionRow?.children[0]?.Layout ?? null
        property: "maximumWidth"
        when: banner.compactActions && !!target
        value: 0
    }
    PanelItems {
        items: banner.actionButtons
        delegate: Rectangle {
            id: plate
            required property var targetItem
            readonly property var caption: banner.actionCaption(targetItem)
            readonly property var box: targetItem?.Layout ?? null
            readonly property bool light: banner.preferences.theme === "light"
            readonly property bool live: !!targetItem?.enabled
            readonly property bool down: live && targetItem.down
            readonly property bool over: live && targetItem.hovered
            // Same secondary role for every action. Composite inside the
            // button only, never on the notification glass.
            readonly property color foreground: Material.role(light, banner.effectiveRegular, "secondary", light ? "#202020" : "#f3f3f3")
            readonly property real strength: light
                ? (!live ? .16 : down ? .70 : over ? .42 : .39)
                : (!live ? .14 : down ? .47 : over ? .28 : .25)
            readonly property real coverage: strength
            // Hover moves towards the opposite neutral secondary token.
            // A change in alpha alone vanishes over black or white.
            readonly property real tone: over && !down ? (light ? 200 : 64) / 255 : (light ? 1 : 0)

            parent: targetItem
            anchors.fill: parent
            z: -1
            radius: 14
            color: Qt.rgba(tone, tone, tone, coverage)
            border.width: live && targetItem.visualFocus ? 1 : 0
            border.color: foreground
            Behavior on color {
                enabled: plate.live && (banner.preferences.motion ?? 100) > 0
                ColorAnimation { duration: Math.min(80, Kirigami.Units.shortDuration); easing.type: Easing.OutCubic }
            }
            // The one-device-pixel edge is confined to this button. Soft
            // horizontal light and darker sides replace the stock bevel.
            // Focus owns the edge exclusively. No backdrop sampling.
            Shapes.Shape {
                id: rim
                anchors.fill: parent
                visible: plate.live && !plate.border.width
                preferredRendererType: Shapes.Shape.CurveRenderer
                readonly property real px: 1 / Math.max(1, Window.window?.devicePixelRatio ?? 1)
                readonly property color side: Qt.alpha("#000000", plate.light ? .10 : .15)
                readonly property color lip: plate.light ? Qt.alpha("#000000", .045) : Qt.alpha("#ffffff", .09)
                Shapes.ShapePath {
                    strokeWidth: -1
                    fillRule: Shapes.ShapePath.OddEvenFill
                    fillGradient: Shapes.LinearGradient {
                        x1: 0; y1: 0; x2: 0; y2: rim.height
                        GradientStop { position: 0; color: plate.over && !plate.down ? Qt.alpha("#ffffff", .26) : rim.lip }
                        GradientStop { position: .26; color: rim.side }
                        GradientStop { position: .74; color: rim.side }
                        GradientStop { position: 1; color: rim.lip }
                    }
                    PathRectangle { width: rim.width; height: rim.height; radius: plate.radius }
                    PathRectangle {
                        x: rim.px; y: rim.px
                        width: Math.max(0, rim.width - 2 * rim.px)
                        height: Math.max(0, rim.height - 2 * rim.px)
                        radius: plate.radius - rim.px
                    }
                }
            }
            Binding { target: plate.targetItem?.background ?? null; property: "visible"; value: false }
            Binding { target: plate.targetItem; property: "leftPadding"; when: banner.compactActions; value: 10 }
            Binding { target: plate.targetItem; property: "rightPadding"; when: banner.compactActions; value: 10 }
            Binding { target: plate.targetItem; property: "topPadding"; when: banner.compactActions; value: 6 }
            Binding { target: plate.targetItem; property: "bottomPadding"; when: banner.compactActions; value: 8 }
            Binding { target: plate.box; property: "leftMargin"; when: banner.compactActions; value: plate.targetItem?.index > 0 ? 8 : 0 }
            Binding { target: plate.box; property: "maximumWidth"; when: banner.compactActions; value: Infinity }
            Binding { target: plate.box; property: "preferredWidth"; when: banner.compactActions; value: Math.max(84, Math.min(152, 20 + Math.ceil(plate.caption?.implicitWidth ?? 0))) }
            Binding { target: plate.box; property: "fillHeight"; when: banner.compactActions; value: true }
            Binding { target: plate.box; property: "preferredHeight"; when: banner.compactActions; value: Math.max(34, 14 + Math.ceil(plate.caption?.implicitHeight ?? 0)) }
            Binding { target: plate.caption; property: "color"; value: plate.foreground }
            Binding { target: plate.caption; property: "renderType"; value: Text.CurveRendering }
            Binding { target: plate.caption; property: "opacity"; value: plate.live ? 1 : .56 }
            Binding { target: plate.caption; property: "wrapMode"; when: banner.compactActions; value: Text.Wrap }
            Binding { target: plate.caption; property: "elide"; when: banner.compactActions; value: Text.ElideNone }
        }
    }

    // DelegatePopup reserves the first column for its critical marker.
    // Plasma also uses its visibility to decide whether to show the timer.
    readonly property var criticalBar: grid?.__firstColumn === 1
        ? Array.from(grid.children).find(item => item instanceof Rectangle
            && item.implicitWidth === 4 && item.Layout.fillHeight && item.Layout.rowSpan === 3) ?? null
        : null
    readonly property bool supported: !!(card?.draggable && header && summary && message && model?.closable
        && !model.dismissable && !model.inHistory && grid.body && !card.mirrored)
    // A named notification icon often aliases the app icon (telegram vs
    // org.telegram.desktop). Real images and file thumbnails stay in the grid.
    readonly property bool namedIcon: typeof model?.icon === "string" && !!model.icon
    readonly property int inset: 52
    readonly property int nameHeight: Math.ceil(nameLabel.implicitHeight) + 11
    // Paired with the notification-only R2 path. No global material preference.
    readonly property bool regularBanner: dockGlass
        && preferences.clearDock === true && preferences.panelLayout === "left"
        && preferences.leftBrightText !== true
    readonly property bool profileRegular: regularBanner && preferences.notificationRegular === true
    readonly property int requestedRegularMode: preferences.theme === "light" ? 2 : 1
    readonly property bool effectiveRegular: profileRegular
        && materialLink.item?.effectiveMode === requestedRegularMode
    // A requested R3 pass may not be available yet. Keep the native
    // window surface until the bridge confirms this exact theme.
    readonly property bool waitingForRegular: profileRegular && !effectiveRegular
    Loader {
        parent: banner.frame?.parent ?? null
        x: banner.frame?.x ?? 0
        y: banner.frame?.y ?? 0
        width: banner.frame?.width ?? 0
        height: banner.frame?.height ?? 0
        active: banner.waitingForRegular && !!banner.frame
        enabled: false
        sourceComponent: Basic.Pane {
            id: nativeSurface
            Binding {
                target: nativeSurface.background
                property: "radius"
                value: 24 // same R24 as the managed notification mask
            }
        }
    }
    Loader {
        id: materialLink
        active: banner.profileRegular
        source: "NotificationScene/Link.qml"
        onLoaded: item.requestedMode = Qt.binding(() => banner.requestedRegularMode)
    }
    // The thin subpixel fringe of LCD text is visible on a transparent
    // Wayland buffer at fractional scales. Keep Qt's selection and metrics.
    readonly property var bodyEdit: Array.from(grid?.body?.children ?? [])
        .find(item => item instanceof TextEdit) ?? null
    Binding {
        target: banner.bodyEdit
        property: "renderType"
        when: banner.regularBanner && !!target
        value: TextEdit.CurveRendering
    }
    Binding {
        target: banner.summary
        property: "renderType"
        when: banner.regularBanner && banner.summary instanceof Text
        value: Text.CurveRendering
    }
    Binding {
        target: nameLabel
        property: "renderType"
        when: banner.regularBanner
        value: Text.CurveRendering
    }
    readonly property color ink: regularBanner
        ? Material.role(preferences.theme === "light", effectiveRegular, "ink", preferences.theme === "light" ? "#202020" : "#f3f3f3") : Kirigami.Theme.textColor
    Binding {
        target: banner.summary
        property: "color"
        when: banner.regularBanner
        value: banner.ink
    }
    Binding {
        target: banner.grid?.body ?? null
        property: "color"
        when: banner.regularBanner
        value: banner.ink
    }
    property int repetitions: 1
    property bool refreshing: false
    function bump(): void {
        ++repetitions
        refreshing = true
        Qt.callLater(() => { refreshing = false })
    }

    // Keep the entire popup, including its margins, on a physical pixel.
    // At 125% a 77 px face used to leave a strip below the compositor mask.
    function alignedHeight(content: real, padding: int, scale: real): int {
        const step = Number.isInteger(scale) ? 1 : Number.isInteger(2 * scale) ? 2 : 4
        const full = Math.max(40, Math.ceil(content)) + padding
        return Math.round((full + 2) / step) * step - padding
    }

    // Plasma owns the window and blur region. Replace only its background
    // frame, and only while this theme and its optical pass are available.
    readonly property var frame: {
        for (const layer of targetItem?.mainItem?.parent?.children ?? []) {
            const face = Array.from(layer.children).find(c => c instanceof KSvg.FrameSvgItem)
            if (face) return face
        }
        return null
    }
    KSvg.Svg {
        id: artwork
        imagePath: "widgets/saikot1-banner"
        onRepaintNeeded: if (banner.regularBanner && banner.bindBorders) Qt.callLater(banner.recheckShadow)
    }
    // Reloading the theme can reattach the standard R16 shadow to the R24 face.
    // Re-run the existing native border setup only on a real art-set refresh.
    function recheckShadow(): void {
        if (!regularBanner || !bindBorders || !frame || !targetItem) return
        // The two writes belong to the same turn. Leaving either border set
        // pending can commit a rectangular region when KSvg changes variants.
        targetItem.borders = 0
        frame.enabledBorders = KSvg.FrameSvg.AllBorders
    }
    readonly property bool dockGlass: supported && !!frame && "borders" in targetItem
        && preferences.enabled === true && preferences.opticalGlass === true
        && preferences.glassStatus === "ready" && preferences.fullscreenGame !== true
        && artwork.fromCurrentImageSet && artwork.isValid()
    Binding {
        target: banner.frame
        property: "imagePath"
        when: banner.dockGlass
        value: artwork.imagePath
    }
    // PlasmaWindow.borders reads the native KSvg frame. The frame dies
    // before the popup, so a Binding that restores borders on frameChanged
    // can call that getter while the window is only partly alive.
    property bool bindBorders: false
    function syncBorders(): void { bindBorders = dockGlass }
    onDockGlassChanged: Qt.callLater(syncBorders)
    Component.onCompleted: Qt.callLater(syncBorders)
    Binding {
        target: banner.targetItem
        property: "borders"
        value: 0
        when: banner.bindBorders && !!banner.targetItem
    }
    Binding {
        target: banner.frame
        property: "enabledBorders"
        value: KSvg.FrameSvg.AllBorders
        delayed: true
        when: banner.dockGlass && banner.bindBorders
    }
    // Keep the 24 px mask. KWin diffuses overlapping content and owns the rim.
    Binding {
        target: banner.frame
        property: "opacity"
        value: 0
        when: banner.dockGlass
    }

    // Only identical, passive, timed notices may share a banner. Do not
    // interrupt a reply, selection, menu or an app-specific action.
    readonly property bool passive: !!(supported && targetItem?.visible && !hover.hovered
        && !targetItem.mainItem?.containsMouse && !options.visible && !grid.menuOpen
        && grid.__firstColumn === 0 && targetItem.effectiveTimeout > 0 && targetItem.resident === false
        && targetItem.isTransient === false && targetItem.hasSomeActions === false && !targetItem.image
        && typeof targetItem.expired === "function"
        && !model.urls?.length && (targetItem.desktopEntry || targetItem.notifyRcName))
    function repeats(other: var): bool {
        return !!other?.passive && passive && other !== banner
            && targetItem.desktopEntry === other.targetItem.desktopEntry
            && targetItem.notifyRcName === other.targetItem.notifyRcName
            && model.applicationName === other.model.applicationName
            && model.originName === other.model.originName && model.urgency === other.model.urgency
            && model.summary === other.model.summary && model.body === other.model.body
            && model.icon === other.model.icon
    }
    Connections {
        target: banner.model
        function onSummaryChanged(): void { banner.repetitions = 1 }
        function onBodyChanged(): void { banner.repetitions = 1 }
    }
    parent: card
    visible: supported
    x: grid?.x ?? 0
    width: card?.width ?? 0
    height: card?.height ?? 0
    z: 2

    Binding {
        target: banner.summary?.Layout ?? null
        property: "leftMargin"
        when: banner.supported
        value: banner.inset
    }
    Binding {
        target: banner.message?.Layout ?? null
        property: "leftMargin"
        when: banner.supported
        value: banner.inset
    }
    Binding {
        target: banner.grid?.icon ?? null
        property: "visible"
        when: banner.supported && banner.namedIcon
        value: false
    }
    // Plasma already compensates its top padding with a negative margin.
    Binding {
        target: banner.targetItem?.mainItem ?? null
        property: "implicitHeight"
        when: banner.supported
        value: banner.alignedHeight((banner.grid?.implicitHeight ?? 0) - (banner.model?.popupTopPadding ?? 0),
                                    (banner.model?.popupTopPadding ?? 0) + (banner.model?.popupBottomPadding ?? 0),
                                    banner.targetItem?.devicePixelRatio ?? 1)
    }
    Binding {
        target: banner.card
        property: "swipe.enabled"
        // The delegate may already be tearing down when the popup closes.
        restoreMode: Binding.RestoreNone
        when: banner.supported
        value: true
    }
    Binding {
        target: banner.header?.contentItem ?? null
        property: "visible"
        when: banner.supported
        value: false
    }
    Binding {
        target: banner.header?.background ?? null
        property: "visible"
        when: banner.supported
        value: false
    }
    Binding {
        target: banner.header
        property: "implicitHeight"
        when: banner.supported
        value: banner.nameHeight
    }
    Binding {
        target: banner.progress
        property: "opacity"
        when: banner.supported && !!banner.progress
        value: 0
    }
    Binding {
        target: banner.criticalBar
        property: "opacity"
        when: banner.supported && !!banner.criticalBar
        value: 0
    }
    Binding {
        target: banner.targetItem
        property: "modelTimeout"
        when: banner.supported && (options.visible || banner.refreshing)
        value: 0
    }

    Kirigami.Icon {
        id: appIcon
        roundToIconSize: false
        x: 2
        y: Math.max(4, Math.min(21, Math.round((banner.height + 10 - height) / 2)))
        width: 40
        height: 40
        source: banner.namedIcon ? banner.model.icon : banner.model?.applicationIconSource || fallback
        fallback: "preferences-desktop-notification"
        // Only known generic status symbols get semantic ink. Preserve application branding,
        // screenshots, file thumbnails and other colored icons from their own sources.
        readonly property string semanticName: String(source).replace(/-symbolic$/, "")
        readonly property bool genericStatus: ["dialog-information", "dialog-question", "dialog-warning",
            "dialog-error", "preferences-desktop-notification"].includes(semanticName)
        readonly property bool nativeInfo: banner.waitingForRegular && genericStatus
            && semanticName !== "dialog-warning" && semanticName !== "dialog-error"
        isMask: (banner.effectiveRegular && genericStatus) || nativeInfo
        Binding {
            target: appIcon
            property: "color"
            when: appIcon.isMask
            value: Material.role(banner.preferences.theme === "light", banner.effectiveRegular,
                appIcon.semanticName === "dialog-error" ? "danger" : appIcon.semanticName === "dialog-warning" ? "warning" : "ink",
                banner.ink)
        }
        smooth: true
    }
    Text {
        id: nameLabel
        x: banner.inset + (banner.grid?.__firstColumn ? 4 : 0)
        y: 11
        width: Math.max(0, banner.width - x - 24)
        font.family: banner.effectiveRegular ? Type.interfaceFamily(banner.preferences.uiFontMode ?? Type.defaultMode) : "Inter"
        font.pointSize: Math.max(9, Kirigami.Theme.defaultFont.pointSize - 1)
        font.weight: Font.Medium
        color: banner.regularBanner ? banner.ink : Qt.alpha(banner.ink, 0.72)
        elide: Text.ElideRight
        textFormat: Text.PlainText
        text: (banner.model?.applicationName || "") + (banner.model?.originName ? " · " + banner.model.originName : "")
            + (banner.repetitions > 1 ? "  ×" + banner.repetitions : "")
    }
    Rectangle {
        anchors.right: nameLabel.left
        anchors.rightMargin: 6
        anchors.verticalCenter: nameLabel.verticalCenter
        width: 6
        height: width
        radius: width / 2
        visible: banner.criticalBar?.visible ?? false
        color: banner.criticalBar?.color ?? "transparent"
    }
    // Let PC3 receive hover directly. The card already tracks the pointer.
    HoverHandler {
        id: hover
        enabled: !banner.actionButtons.length
    }
    PC3.ToolButton {
        id: closeButton
        x: banner.width - width + 5
        y: 3
        width: 28
        height: 28
        text: banner.header?.contentItem?.closeButtonTooltip ?? ""
        display: T.AbstractButton.IconOnly
        opacity: (hover.enabled ? hover.hovered : banner.card?.hovered)
            || activeFocus || hovered || Kirigami.Settings.tabletMode ? 1 : 0
        padding: 0
        background: Rectangle {
            anchors.centerIn: parent
            width: 19
            height: width
            radius: width / 2
            color: Qt.alpha(banner.ink, closeButton.down ? .25 : closeButton.hovered ? .17 : .09)
        }
        contentItem: Item {
            Kirigami.Icon {
                anchors.centerIn: parent
                width: 13
                height: 13
                isMask: true
                color: banner.ink
                source: "window-close-symbolic"
            }
        }
        onClicked: banner.model?.closeClicked()
        Keys.onMenuPressed: if (banner.model?.configurable) options.popup()
    }

    // Leave the native selection/link menu in the message body alone.
    TapHandler {
        enabled: banner.supported && !!banner.model?.configurable
        acceptedButtons: Qt.RightButton
        onTapped: point => {
            if (point.position.x < banner.inset || point.position.y <= banner.summary.y + banner.summary.height)
                options.popup(point.position)
        }
    }
    PC3.Menu {
        id: options
        PC3.MenuItem {
            text: banner.model?.configureActionLabel || Lang.pick("Настроить уведомления", "Configure notifications")
            icon.name: "configure"
            onTriggered: banner.model?.configureClicked()
        }
    }
}
