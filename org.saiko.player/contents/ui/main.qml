pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import org.kde.plasma.components as PC3
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.private.mpris as Mpris
import org.kde.plasma.workspace.dbus as DBus
import "SaikoT1" as P
import "SaikoT1/Language.js" as Lang

PlasmoidItem {
    id: root
    PanelPopupMotion { standalone: root }
    preferredRepresentation: compactRepresentation
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    Plasmoid.status: PlasmaCore.Types.HiddenStatus
    Layout.minimumWidth: panelWidth
    Layout.preferredWidth: panelWidth
    Layout.maximumWidth: panelWidth
    Layout.fillHeight: true
    toolTipTextFormat: Qt.PlainText
    toolTipItem: P.CompactTip {
        heading: root.toolTipMainText
        detail: root.toolTipSubText
    }
    // The compact control and the track share Plasma's single, panel-aware tip.
    readonly property bool transportHovered: compactRepresentationItem?.overControl ?? false
    readonly property string transportHint: playing ? Lang.pick("Пауза", "Pause") : Lang.pick("Продолжить", "Resume")
    toolTipMainText: transportHovered ? transportHint : title
    toolTipSubText: transportHovered ? "" : byline || (identity !== title ? identity : "")
    Mpris.Mpris2Model { id: media }
    DBus.DBusServiceWatcher {
        watchedService: "org.saiko.T1"
        onRegisteredChanged: if (registered) saikot1.updateAll()
    }
    DBus.Properties {
        id: saikot1
        service: "org.saiko.T1"
        path: "/SaikoT1"
        iface: service
    }
    readonly property bool wheelEnabled: {
        const state = saikot1.properties?.State
        try {
            return JSON.parse(state?.value ?? state ?? "{}").playerWheel !== false
        } catch (error) {
            return true
        }
    }
    readonly property var player: media.currentPlayer
    readonly property int playback: player?.playbackStatus ?? Mpris.PlaybackStatus.Unknown
    readonly property bool playing: playback === Mpris.PlaybackStatus.Playing
    property bool showPlayer: false
    function singleLine(value) {
        return (value ?? "").replace(/\s+/g, " ").trim()
    }
    readonly property string identity: singleLine(player?.identity)
    readonly property string artist: singleLine(player?.artist)
    readonly property string title: singleLine(player?.track) || artist || identity || Lang.pick("Нет воспроизведения", "Nothing playing")
    readonly property string byline: artist !== title ? artist : ""
    readonly property real lengthUs: player?.length ?? 0
    readonly property real elapsed: Math.max(0, player?.position ?? 0)
    readonly property int coverSize: 20
    // Keep the 28 px cover-only layout and give the artwork more room
    // as soon as the full label fits.
    readonly property int minInset: (controlSize - coverSize) / 2
    readonly property int inset: minInset + Math.min(3, Math.max(0, space.limit - minTextWidth))
    readonly property int textGap: 7
    readonly property int controlSize: 28
    readonly property int controlGap: 2
    PanelSpace {
        id: space
        panel: root.Plasmoid.containment
        view: root.Window.window
        player: root
    }
    readonly property int minTextWidth: coverSize + textGap + minInset + controlGap + 2 * controlSize
    readonly property int fixedWidth: coverSize + textGap + inset + controlGap + controlSize
    readonly property bool titleOnly: Math.ceil(measure.implicitWidth) + fixedWidth > space.limit
    readonly property bool showText: space.limit >= minTextWidth
    readonly property bool showTransport: space.limit >= 2 * controlSize + controlGap
    readonly property int panelWidth: {
        if (!showPlayer || space.limit < controlSize) return 0
        if (!showTransport) return controlSize
        if (!showText) return 2 * controlSize + controlGap
        return Math.min(space.limit, fixedWidth + Math.ceil(titleOnly ? trackMeasure.implicitWidth : measure.implicitWidth))
    }
    // CompactApplet temporarily replaces the applet status on expansion and
    // writes its saved value back on close. Sync after that write so the grid
    // releases the entire slot, including its own inter-applet spacing.
    function syncPanelStatus() {
        if (!root.expanded) {
            Plasmoid.status = root.panelWidth > 0 ? PlasmaCore.Types.ActiveStatus : PlasmaCore.Types.HiddenStatus
        }
    }
    // Hide only the tooltip currently owned by this applet. The shell's
    // normal fade can leave its text visible through the translucent card.
    function dismissTip() {
        const tip = root.toolTipItem
        const area = root.compactRepresentationItem?.parent?.parent
        if (tip && tip.Window.window?.mainItem === tip && area instanceof PlasmaCore.ToolTipArea
                && area.mainItem === tip && typeof area.hideImmediately === "function") {
            area.hideImmediately()
        }
    }
    readonly property bool occupiesSlot: panelWidth > 0
    onOccupiesSlotChanged: {
        if (!occupiesSlot) {
            dismissTip()
            expanded = false
        }
        Qt.callLater(syncPanelStatus)
    }
    onPlaybackChanged: {
        grace.stop()
        if (playback === Mpris.PlaybackStatus.Playing) {
            showPlayer = true
        } else if (playback === Mpris.PlaybackStatus.Paused) {
            if (showPlayer && !expanded) grace.start()
        } else {
            showPlayer = false
            expanded = false
        }
    }
    onExpandedChanged: {
        if (root.expanded && !root.panelWidth) {
            root.expanded = false
            return
        }
        if (!root.expanded) Qt.callLater(syncPanelStatus)
        if (root.expanded) {
            dismissTip()
            grace.stop()
            player?.updatePosition()
        } else if (playback === Mpris.PlaybackStatus.Paused && showPlayer) {
            grace.restart()
        }
    }
    Timer { id: grace; interval: 15000; onTriggered: root.showPlayer = false }
    Timer {
        interval: 1000
        repeat: true
        running: root.expanded && root.playing && root.lengthUs > 0
        onTriggered: root.player?.updatePosition()
    }
    function clock(us) {
        const sec = Math.max(0, Math.floor(us / 1000000))
        const mm = Math.floor(sec / 60)
        return (mm >= 60 ? Math.floor(mm/60) + ":" + String(mm%60).padStart(2,"0") : mm) +
            ":" + String(sec%60).padStart(2,"0")
    }
    // CompactApplet handles unclaimed Enter presses by expanding the whole
    // applet. Keep them on the focused action, just like Space.
    function activateKey(button, event) {
        if (event.key !== Qt.Key_Return && event.key !== Qt.Key_Enter) return
        event.accepted = true
        if (!event.isAutoRepeat && button.enabled && button.visible) button.clicked()
    }
    component Artwork: Item {
        id: art
        required property int extent
        required property bool active
        readonly property int pixels: Math.ceil(extent * (Window.window?.devicePixelRatio ?? Screen.devicePixelRatio))
        readonly property bool software: GraphicsInfo.api === GraphicsInfo.Software
        readonly property string source: active && root.occupiesSlot ? root.player?.artUrl ?? "" : ""
        Image {
            id: flat
            anchors.fill: parent
            visible: art.software
            source: art.software ? art.source : ""
            asynchronous: true
            sourceSize: Qt.size(art.pixels, art.pixels)
            fillMode: Image.PreserveAspectCrop
            clip: true
        }
        Rectangle {
            anchors.fill: parent
            radius: width * .19
            color: Qt.alpha(root.palette.link, 0.12)
            visible: (art.software ? flat.status : image.status) !== Image.Ready
            Kirigami.Icon {
                width: parent.width * .64
                height: width
                anchors.centerIn: parent
                source: "media-playback-symbolic"
                isMask: true
                color: root.palette.link
            }
        }
        Kirigami.ShadowedImage {
            id: image
            anchors.fill: parent
            source: art.software ? "" : art.source
            asynchronous: true
            visible: status === Image.Ready
            fillMode: Image.PreserveAspectCrop
            sourceSize: Qt.size(art.pixels, art.pixels)
            radius: width * .19
        }
    }
    component PlayPause: P.Action {
        glyph: root.playing ? "media-playback-pause-symbolic" : "media-playback-start-symbolic"
        hint: root.transportHint
        enabled: !!(root.playing ? root.player?.canPause : root.player?.canPlay)
        onClicked: root.player?.PlayPause()
        Keys.onPressed: event => root.activateKey(this, event)
    }

    // The panel host extends its activation frame through both panel margins.
    // Keep that layer out of this wide, two-action widget.
    readonly property var expansionMark: {
        const wrapper = root.compactRepresentationItem?.parent?.parent
        return wrapper?.objectName === "org.kde.desktop-CompactApplet" &&
            wrapper.plasmoidItem === root ? wrapper.expandedFeedback ?? null : null
    }
    Binding {
        target: root.expansionMark
        property: "visible"
        when: !!root.expansionMark
        value: false
        restoreMode: Binding.RestoreBindingOrValue
    }

    component PanelFeedback: Item {
        id: feedback
        required property var control
        property bool selected: false
        property int inset: 0
        readonly property real contentOffset: surface.contentOffset
        P.PanelHighlight {
            id: surface
            followPanel: feedback.inset === 0
            anchors.centerIn: parent
            width: parent.width - 2 * feedback.inset
            height: Math.min(implicitHeight, parent.height - 2 * feedback.inset)
            pressed: feedback.control.down || (feedback.selected && feedback.control.hovered)
            outlined: feedback.control.visualFocus
            opacity: feedback.selected || feedback.control.hovered || pressed || outlined ? 1 : 0
        }
    }
    // Measure with the same layout as the label. advanceWidth can miss the
    // final glyph's right bearing and make a short title appear truncated.
    component TitleMeasure: Text {
        visible: false
        textFormat: Text.PlainText
        font.family: "Inter"
        font.weight: Font.Medium
        font.pixelSize: 12
    }
    TitleMeasure {
        id: measure
        text: root.byline ? root.byline + "  ·  " + root.title : root.title
    }
    TitleMeasure {
        id: trackMeasure
        text: root.title
    }
    compactRepresentation: Item {
        id: compact
        MediaWheel { player: root.player; enabled: root.wheelEnabled && compact.hasRoom }
        // Plasma assigns the outer item's visibility when it opens the popup.
        // Suppress both descendants even if the host keeps a zero-width item.
        readonly property bool hasRoom: root.panelWidth > 0 && width > 0
        readonly property bool overControl: hasRoom && transportButton.visible && transportButton.hovered
        implicitWidth: root.panelWidth
        implicitHeight: 32
        PanelFeedback {
            id: trackSurface
            visible: compact.hasRoom
            anchors.centerIn: parent
            width: parent.width
            height: root.controlSize
            control: trackButton
            selected: root.expanded
        }
        RowLayout {
            visible: compact.hasRoom
            enabled: visible
            onVisibleChanged: {
                if (!visible) {
                    trackButton.focus = false
                    transportButton.focus = false
                }
            }
            // Plasma can reserve less inner height than the transport button needs.
            // Center the entire row, including its hit areas, in that space.
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: trackSurface.contentOffset
            width: parent.width
            height: Math.max(parent.height, implicitHeight)
            spacing: root.controlGap
            PC3.ToolButton {
                id: trackButton
                Layout.fillWidth: true
                Layout.preferredHeight: root.controlSize
                Accessible.name: measure.text
                hoverEnabled: true
                onClicked: root.expanded = !root.expanded
                Keys.onPressed: event => root.activateKey(trackButton, event)
                leftPadding: root.inset; rightPadding: 0; topPadding: 0; bottomPadding: 0
                background: null
                contentItem: RowLayout {
                    spacing: root.textGap
                    Artwork {
                        extent: root.coverSize
                        active: compact.hasRoom
                        Layout.preferredWidth: extent
                        Layout.preferredHeight: extent
                    }
                    P.Label {
                        Layout.fillWidth: true
                        visible: root.showText
                        maximumLineCount: 1
                        text: root.titleOnly ? trackMeasure.text : measure.text
                        font: measure.font
                    }
                }
            }
            PlayPause {
                id: transportButton
                visible: root.showTransport
                onVisibleChanged: {
                    if (!visible && activeFocus && compact.hasRoom)
                        trackButton.forceActiveFocus(Qt.TabFocusReason)
                }
                hint: ""
                Accessible.name: root.transportHint
                Layout.preferredHeight: root.controlSize
                Layout.preferredWidth: root.controlSize
                glyphSize: 16
                hoverEnabled: true
                background: PanelFeedback { control: transportButton; inset: 3 }
            }
        }
    }
    fullRepresentation: P.Frame {
        id: card
        MediaWheel { player: root.player; enabled: root.wheelEnabled && root.expanded }
        panelWidth: 326
        panelHeight: 184
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                spacing: 15
                Artwork {
                    extent: 76
                    active: root.expanded
                    Layout.preferredWidth: extent
                    Layout.preferredHeight: extent
                }
                ColumnLayout {
                    spacing: 5
                    Layout.fillWidth: true
                    P.Label { Layout.fillWidth: true; text: root.identity; color: card.accent; font.pixelSize: 11 }
                    P.Label { Layout.fillWidth: true; text: root.title; font.pixelSize: 17; font.weight: Font.DemiBold }
                    P.Label { Layout.fillWidth: true; text: root.byline || root.singleLine(root.player?.album); color: card.sub }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                visible: root.lengthUs > 0
                P.Label { text: root.clock(root.elapsed); color: card.sub; font.pixelSize: 11 }
                MouseArea {
                    id: seek
                    Layout.fillWidth: true
                    Layout.preferredHeight: 23
                    enabled: !!root.player?.canSeek
                    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: event => root.player.position = Math.round(root.lengthUs * event.x / width)
                    P.Meter {
                        width: parent.width
                        anchors.verticalCenter: parent.verticalCenter
                        fraction: root.lengthUs > 0 ? root.elapsed / root.lengthUs : 0
                    }
                }
                P.Label { text: root.clock(root.lengthUs); color: card.sub; font.pixelSize: 11 }
            }
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 19
                P.Action {
                    glyph: "media-skip-backward-symbolic"
                    hint: Lang.pick("Предыдущий трек", "Previous track")
                    enabled: !!root.player?.canGoPrevious
                    onClicked: root.player.Previous()
                    Keys.onPressed: event => root.activateKey(this, event)
                }
                PlayPause { lit: true; implicitWidth: 52; implicitHeight: 39; glyphSize: 21 }
                P.Action {
                    glyph: "media-skip-forward-symbolic"
                    hint: Lang.pick("Следующий трек", "Next track")
                    enabled: !!root.player?.canGoNext
                    onClicked: root.player.Next()
                    Keys.onPressed: event => root.activateKey(this, event)
                }
            }
        }
    }
}
