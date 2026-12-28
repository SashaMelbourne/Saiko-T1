pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.kde.kirigami.primitives as Primitives
import org.kde.plasma.core as PlasmaCore

// Only decorate the dock's own items. Plasma retains the
// window model, PipeWire stream, media controls, actions and hover delay.
QtObject {
    id: root
    required property var dock
    required property var launcher
    // Kickoff's tooltip belongs to the compact applet wrapper. Window
    // previews and pinned apps each share one loader across all tasks.
    // toolTipAreaItem can still point at the previous icon on handoff.
    readonly property var menuWrapper: {
        if (!dock) return null
        let item = launcher?.compactRepresentationItem
        while (item && item !== launcher) {
            if (item instanceof PlasmaCore.ToolTipArea) return item
            item = item.parent
        }
        return null
    }
    readonly property var menuTip: menuWrapper?.mainItem ?? null
    // Hide only Kickoff's expanded background. Other applets share the tabbar SVG.
    property Binding launcherFeedback: Binding {
        target: root.menuWrapper?.expandedFeedback ?? null
        property: "visible"
        when: !!target
        value: false
        restoreMode: Binding.RestoreBindingOrValue
    }
    readonly property var tasks: Array.from(dock?.taskList?.children ?? [])

    // Blend in just over a quarter of Plasma's active icon (~7% lightening).
    // Keep the frame, badges and input native, including in software rendering.
    component IconLight: Kirigami.Icon {
        id: light
        required property var glyph
        required property bool over
        parent: glyph ?? null
        anchors.fill: parent
        // Keep only the native icon loaded in the idle state. Retain the
        // overlay through the fade, including when hover reverses.
        source: visible ? glyph?.source ?? "" : ""
        active: true
        animated: false
        visible: opacity > 0
        opacity: over ? 0.265 : 0
        Behavior on opacity {
            id: fade
            NumberAnimation {
                duration: Math.round((fade.targetValue > 0 ? 150 : 200) * Kirigami.Units.longDuration / 200)
                easing.type: Easing.InOutSine
            }
        }
        // A launcher can turn into a running task in the same slot. Acquire
        // its active binding on hover, after Plasma has recycled the delegate.
        Binding {
            target: light.glyph
            property: "active"
            when: !!light.glyph && (light.over || light.opacity > 0)
            value: false
            restoreMode: Binding.RestoreBindingOrValue
        }
    }

    function launcherIcon(item: var, depth: int): var {
        if (item instanceof Kirigami.Icon) return item
        if (!item || depth <= 0) return null
        for (const child of item.children) {
            const icon = launcherIcon(child, depth - 1)
            if (icon) return icon
        }
        return null
    }
    property IconLight menuLight: IconLight {
        glyph: root.dock ? root.launcherIcon(root.launcher?.compactRepresentationItem, 3) : null
        over: !!root.menuWrapper?.containsMouse
    }
    property PanelItems taskLights: PanelItems {
        items: root.tasks.filter(task => "highlighted" in task && !task.inPopup)
        delegate: IconLight {
            required property var targetItem
            readonly property var box: Array.from(targetItem?.children ?? []).find(child =>
                child instanceof Loader && typeof child.adjustMargin === "function")
            glyph: Array.from(box?.children ?? []).find(child => child instanceof Kirigami.Icon) ?? null
            over: !!targetItem?.highlighted
        }
    }

    readonly property var tip: tasks.find(t => t.isWindow)?.mainItem ?? null
    readonly property var pinnedTip: tasks.find(t => t.isWindow === false)?.mainItem ?? null
    readonly property var page: tip?.item ?? null
    readonly property bool dark: Kirigami.Theme.textColor.hslLightness > 0.5
    readonly property color ink: dark ? "#ffffff" : "#000000"

    // ToolTipDialog is shared. Setting a margin can synchronously re-enter
    // its positioning code, so let Plasma finish the handoff between tasks.
    function dialogFor(content: var): var {
        const popup = content?.Window.window
        return popup && "margin" in popup && popup.mainItem === content ? popup : null
    }
    readonly property var ownedPopup: dialogFor(menuTip) ?? dialogFor(pinnedTip) ?? dialogFor(tip)
    property QtObject spacedPopup: null
    function syncGap(): void { spacedPopup = ownedPopup }
    onOwnedPopupChanged: Qt.callLater(syncGap)
    property Binding gap: Binding {
        target: root.spacedPopup
        property: "margin"
        when: !!root.spacedPopup
        value: 10
    }

    function isWindow(item: var): bool {
        return !!item && "submodelIndex" in item && "isReadyForPainting" in item && "title" in item
    }
    property Instantiator cards: Instantiator {
        model: {
            if (!root.tip?.isWin || !root.page) return []
            if (root.isWindow(root.page)) return [root.page]
            const view = root.page.contentItem
            return view instanceof ListView ? Array.from(view.contentItem.children).filter(root.isWindow) : []
        }
        delegate: QtObject {
            id: card
            required property var modelData
            readonly property var header: modelData?.children.find(c => "labelInset" in c) ?? null
            readonly property var body: modelData?.children.find(c => "winId" in c) ?? null
            readonly property var row: header?.children.find(c => c instanceof RowLayout) ?? null
            readonly property var labels: row?.children.find(c => c instanceof ColumnLayout) ?? null
            readonly property var title: labels?.children.find(c => "somethingVisible" in c) ?? null
            readonly property var heading: labels?.children.find(c => "level" in c) ?? null
            // The close button can be hosted by either of two LayoutItemProxies.
            readonly property var close: row?.children.find(c => c.target?.icon?.name === "window-close")?.target ?? null
            readonly property bool ready: !!body && !!title && !!heading && !!close
            readonly property bool preview: ready && body.visible
            readonly property bool rtl: Application.layoutDirection === Qt.RightToLeft
            readonly property bool hot: preview && modelData?.index >= 0 && modelData.visible
                && (hover.hovered || !!mark?.visible || close.hovered)
            readonly property bool overButton: hot && hover.hovered
                && close.contains(close.mapFromItem(tracker, hover.point.position))
            readonly property string caption: modelData?.title && modelData.title !== "—"
                && !modelData.titleIncludesTrack ? modelData.title : root.tip?.appName ?? ""
            property Item tracker: Item {
                parent: card.header
                width: parent?.width ?? 0
                height: card.preview ? card.body.y : parent?.height ?? 0
                z: 5
                enabled: card.preview && card.modelData?.index >= 0
                HoverHandler { id: hover; blocking: false }
            }

            // Preserve a fixed slot. Invisible actions must not be hit.
            property Binding showClose: Binding {
                target: card.close
                property: "opacity"
                when: card.ready
                value: card.hot ? 1 : 0
            }
            property Binding enableClose: Binding {
                target: card.close
                property: "enabled"
                when: card.ready && !card.hot
                value: false
            }
            property Binding hideButtonFrame: Binding {
                target: card.close?.background ?? null
                property: "visible"
                when: card.ready && !!card.close.background && !card.close.visualFocus
                value: false
            }
            property Rectangle buttonTint: Rectangle {
                parent: card.close
                anchors.centerIn: parent
                width: 24
                height: 24
                radius: 8
                z: -1
                color: root.ink
                opacity: card.close?.down ? 0.06 : card.overButton ? 0.04 : 0
                enabled: false
                Behavior on opacity { NumberAnimation { duration: 80 } }
            }
            property Binding closeWidth: Binding {
                target: card.close
                property: "icon.width"
                when: card.ready
                value: 16
            }
            property Binding closeHeight: Binding {
                target: card.close
                property: "icon.height"
                when: card.ready
                value: 16
            }
            property Binding buttonTop: Binding {
                target: card.close?.Layout ?? null
                property: "topMargin"
                when: card.preview
                value: 4
            }
            property Binding buttonBottom: Binding {
                target: card.close?.Layout ?? null
                property: "bottomMargin"
                when: card.preview
                value: 4
            }
            property Binding buttonEdge: Binding {
                target: card.close?.Layout ?? null
                property: card.rtl ? "leftMargin" : "rightMargin"
                when: card.preview
                value: 5
            }

            // One title line per window. Keep virtual desktop/activity labels,
            // badges and the native fallback for launchers without a window.
            property Binding headingText: Binding {
                target: card.heading
                property: "text"
                when: card.preview
                value: card.caption
            }
            property Binding headingOpacity: Binding {
                target: card.heading
                property: "opacity"
                when: card.preview
                value: 1
            }
            property Binding headingFace: Binding {
                target: card.heading
                property: "font.family"
                when: card.preview
                value: "Inter"
            }
            property Binding headingSize: Binding {
                target: card.heading
                property: "font.pointSize"
                when: card.preview
                value: Math.max(10, Kirigami.Theme.defaultFont.pointSize)
            }
            property Binding headingWeight: Binding {
                target: card.heading
                property: "font.weight"
                when: card.preview
                value: card.title?.font.bold ? Font.DemiBold : Font.Medium
            }
            property Binding extraLine: Binding {
                target: card.title
                property: "visible"
                when: card.preview
                value: false
            }
            property Binding titleTop: Binding {
                target: card.labels?.Layout ?? null
                property: "topMargin"
                when: card.preview
                value: 0
            }
            property Binding titleInset: Binding {
                target: card.labels?.Layout ?? null
                property: card.rtl ? "rightMargin" : "leftMargin"
                when: card.preview
                value: 32
            }
            property Kirigami.Icon appIcon: Kirigami.Icon {
                parent: card.header
                visible: card.preview
                width: 16
                height: 16
                x: card.rtl && parent ? parent.width - width - 8 : 8
                anchors.verticalCenter: parent.verticalCenter
                source: root.tip?.icon ?? ""
            }
            property Binding previewHeight: Binding {
                target: card.body?.Layout ?? null
                property: "preferredHeight"
                when: card.preview
                value: Math.round((root.tip?.tooltipInstanceMaximumWidth ?? 288) * 0.58)
            }
            readonly property var mark: body?.children.find(c => "pressed" in c && "hovered" in c) ?? null
            property Binding plainImage: Binding {
                target: card.mark
                property: "opacity"
                when: card.preview && !!card.mark
                value: 0
            }
            property Rectangle feedback: Rectangle {
                parent: card.header
                z: -3
                width: parent?.width ?? 0
                height: (card.body?.y ?? 0) + (card.body?.height ?? 0)
                color: root.ink
                radius: 10
                enabled: false
                opacity: card.preview && card.hot ? 0.04 : 0
                Behavior on opacity { NumberAnimation { duration: 80 } }
            }

            // The video item is letterboxed. Use its painted rectangle so the
            // radius follows the actual window, including portrait windows.
            readonly property var stream: body?.children.find(c => c instanceof Loader
                && c.item && "hasThumbnail" in c.item)?.item ?? null
            readonly property var shadow: stream ? body?.children.find(c => c instanceof Loader
                && c.item?.source === stream && "horizontalOffset" in c.item) ?? null : null
            property Binding noBlackShadow: Binding {
                target: card.shadow
                property: "visible"
                when: card.preview && !!card.shadow
                value: false
            }
            property Loader clipper: Loader {
                parent: card.body
                active: card.preview && !!card.stream?.hasThumbnail && card.stream.paintedRect?.width > 0
                    && GraphicsInfo.api !== GraphicsInfo.Software
                enabled: false
                x: active ? card.stream.parent.x + card.stream.paintedRect.x : 0
                y: active ? card.stream.parent.y + card.stream.paintedRect.y : 0
                width: active ? card.stream.paintedRect.width : 0
                height: active ? card.stream.paintedRect.height : 0
                sourceComponent: Primitives.ShadowedTexture {
                    radius: 8
                    shadow.size: 5
                    shadow.yOffset: 1
                    shadow.color: Qt.rgba(0, 0, 0, 0.14)
                    source: ShaderEffectSource {
                        sourceItem: card.stream
                        sourceRect: card.stream?.paintedRect ?? Qt.rect(0,0,0,0)
                        hideSource: true
                    }
                }
            }
        }
    }
}
