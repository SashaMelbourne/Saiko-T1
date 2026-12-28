pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import org.kde.plasma.components as PC3
import "Language.js" as Lang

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
    readonly property bool supported: !!(card?.draggable && header && summary && message && model?.closable
        && !model.dismissable && !model.inHistory && grid.body && !card.mirrored)
    // A named notification icon often aliases the app icon (telegram vs
    // org.telegram.desktop). Real images and file thumbnails stay in the grid.
    readonly property bool namedIcon: typeof model?.icon === "string" && !!model.icon
    readonly property int inset: 52
    readonly property int nameHeight: Math.ceil(nameLabel.implicitHeight) + 11
    readonly property color ink: Kirigami.Theme.textColor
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
    KSvg.Svg { id: artwork; imagePath: "widgets/saikot1-banner" }
    readonly property bool dockGlass: supported && !!frame && "borders" in targetItem
        && preferences.enabled === true && preferences.opticalGlass === true
        && preferences.glassStatus === "ready" && preferences.fullscreenGame !== true
        && artwork.fromCurrentImageSet && artwork.isValid()
    readonly property bool light: ink.hslLightness < .5
    readonly property real strength: Math.max(.60, Math.min(1.40, (preferences.glass ?? 75) / 100))
    readonly property real nativeAlpha: light ? .61 : .415
    readonly property real baseAlpha: (light ? .125 : .21) * strength / .75
    Binding {
        target: banner.frame
        property: "imagePath"
        when: banner.dockGlass
        value: artwork.imagePath
    }
    // Drop the native 16 px shadow first. Restore all four edges on the
    // 24 px face only, after Plasma has propagated the border change.
    Binding {
        target: banner.targetItem
        property: "borders"
        value: 0
        when: banner.dockGlass
    }
    Binding {
        target: banner.frame
        property: "enabledBorders"
        value: KSvg.FrameSvg.AllBorders
        delayed: true
        when: banner.dockGlass && banner.targetItem.borders === 0
    }
    Loader {
        id: overlap
        active: banner.dockGlass && banner.preferences.adaptiveGlass !== false
        sourceComponent: PanelOverlap {
            bounds: Qt.rect(banner.targetItem?.x ?? 0, banner.targetItem?.y ?? 0,
                            banner.targetItem?.width ?? 0, banner.targetItem?.height ?? 0)
        }
    }
    readonly property var tracker: overlap.item
    readonly property bool occupied: !!tracker?.occupied
    Binding {
        target: banner.frame
        property: "opacity"
        value: banner.occupied ? 1 : banner.baseAlpha / banner.nativeAlpha
        when: banner.dockGlass
    }
    Rectangle {
        parent: banner.frame?.parent ?? null
        anchors.fill: parent
        anchors.margins: .45
        radius: 24
        antialiasing: true
        visible: banner.dockGlass && banner.occupied
        color: banner.light ? "#fafafa" : "#0c0c0c"
        opacity: ((banner.light ? .73 : .72) - banner.nativeAlpha) / (1 - banner.nativeAlpha)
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
        target: banner.targetItem
        property: "modelTimeout"
        when: banner.supported && (options.visible || banner.refreshing)
        value: 0
    }

    Kirigami.Icon {
        id: appIcon
        x: 2
        y: Math.max(4, Math.min(21, Math.round((banner.height + 10 - height) / 2)))
        width: 40
        height: 40
        source: banner.namedIcon ? banner.model.icon : banner.model?.applicationIconSource || fallback
        fallback: "preferences-desktop-notification"
        smooth: true
    }
    Text {
        id: nameLabel
        x: banner.inset + (banner.grid?.__firstColumn ? 4 : 0)
        y: 11
        width: Math.max(0, banner.width - x - 24)
        font.family: "Inter"
        font.pointSize: Math.max(9, Kirigami.Theme.defaultFont.pointSize - 1)
        font.weight: Font.Medium
        color: Qt.alpha(banner.ink, 0.72)
        elide: Text.ElideRight
        textFormat: Text.PlainText
        text: (banner.model?.applicationName || "") + (banner.model?.originName ? " · " + banner.model.originName : "")
            + (banner.repetitions > 1 ? "  ×" + banner.repetitions : "")
    }
    HoverHandler { id: hover }
    PC3.ToolButton {
        id: closeButton
        x: banner.width - width + 5
        y: 3
        width: 28
        height: 28
        text: banner.header?.contentItem?.closeButtonTooltip ?? ""
        display: T.AbstractButton.IconOnly
        opacity: hover.hovered || activeFocus || hovered || Kirigami.Settings.tabletMode ? 1 : 0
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
