// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import QtQuick.Controls as Controls
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

Item {
    id: view
    readonly property color ink: T1.panelInk(profile)
    readonly property bool russian: Qt.locale().name.startsWith("ru")
    readonly property bool motion: (profile.motion ?? 100) > 0 && Kirigami.Units.shortDuration > 0
    readonly property int duration: motion ? Math.round(Kirigami.Units.longDuration * 1.35) : 0
    onMotionChanged: if (!motion) {
        pulse.stop()
        fields.change = 0
        if (closing.running) {
            closing.stop()
            fileShelf?.clear()
        }
        release.stop()
        if (fileShelf) fileShelf.occupied = fit
    }
    readonly property bool over: hover.hovered || !!fileShelf?.outgoing || menu.visible || allFiles.visible
    readonly property bool incoming: !!fileShelf?.incoming
    readonly property int amount: fileShelf?.count ?? 0
    readonly property bool hasTray: (amount > 0 && !closing.running) || incoming
    // Keep thumbnails alive during collapse. Finish a pending clear before
    // the next drag can deliver new files, including on an immediate reversal.
    function clearFiles(): void {
        if (motion) closing.restart()
        else fileShelf.clear()
    }
    Timer {
        id: closing
        interval: view.duration
        onTriggered: fileShelf.clear()
    }
    Component.onDestruction: if (closing.running) fileShelf?.clear()
    onIncomingChanged: if (incoming && closing.running) {
        closing.stop()
        fileShelf.clear()
    }
    readonly property var job: transfer.item
    ActivityDeck {
        id: deck
        copying: !!view.job?.available
        recent: !!fileShelf?.recent?.fileUrl
        over: view.over
    }
    readonly property bool transferring: deck.active === "kio"
    readonly property bool timing: deck.active === "timer"
    readonly property bool capturing: deck.active === "capture"
    readonly property bool hasAction: !!deck.active
    readonly property bool shown: hasTray || hasAction
    readonly property int fit: !shown ? 0 : hasTray && hasAction ? 104 : 54
    onFitChanged: {
        release.stop()
        if (fileShelf && (!motion || fit >= fileShelf.occupied)) fileShelf.occupied = fit
        else release.restart()
    }
    Timer {
        id: release
        interval: view.duration
        onTriggered: if (fileShelf) fileShelf.occupied = view.fit
    }

    // Keep the layer surface fixed. This rectangle drives the actual KWin
    // scene sample, input region and content centres in the same frame.
    property real reveal: shown ? 1 : 0
    property real head: hasAction ? 1 : 0
    property real row: hasTray ? 1 : 0
    property real offer: incoming ? 1 : 0
    // The short invitation fits only an empty shelf. While adding to a
    // populated row, keep its thumbnails and both trailing actions aligned.
    property real span: targetSpan
    readonly property real targetSpan: hasAction || amount === 1 ? width
        : incoming && !amount ? Math.min(width, 202) : Math.min(width, Math.max(136, amount * 44 + 48))
    readonly property real extent: Math.min(width, Math.max(0, span * reveal + 8 * offer))
    readonly property real depth: Math.max(0, Math.min(110, 50 * (head + row) + 4 * reveal + 5 * offer))
    readonly property rect plate: Qt.rect(Math.round((width-extent)/2), 0, Math.round(extent), Math.round(depth))

    component Shift: NumberAnimation {
        duration: view.duration
        easing.type: Easing.BezierSpline
        easing.bezierCurve: [.19,.76,.22,1.055,1,1]
    }
    // Qt keeps an in-flight Behavior running when disabled. Rebind once
    // after the interceptor is disabled to settle it without losing updates.
    Behavior on reveal {
        enabled: view.motion
        onEnabledChanged: if (!enabled) view.reveal = Qt.binding(() => Number(view.shown))
        Shift { easing.bezierCurve: [.28,.05,.22,1.08,1,1] }
    }
    Behavior on head {
        enabled: view.motion
        onEnabledChanged: if (!enabled) view.head = Qt.binding(() => Number(view.hasAction))
        Shift {}
    }
    Behavior on row {
        enabled: view.motion
        onEnabledChanged: if (!enabled) view.row = Qt.binding(() => Number(view.hasTray))
        Shift {}
    }
    Behavior on span {
        enabled: view.motion
        onEnabledChanged: if (!enabled) view.span = Qt.binding(() => view.targetSpan)
        Shift {}
    }
    Behavior on offer {
        enabled: view.motion
        onEnabledChanged: if (!enabled) view.offer = Qt.binding(() => Number(view.incoming))
        Shift { duration: Math.round(view.duration * .7) }
    }
    HoverHandler { id: hover }
    Loader {
        id: transfer
        visible: false
        source: "TransferSource.qml"
    }
    Loader {
        visible: false
        source: "ClipboardImages.qml"
    }
    Loader {
        id: downloads
        visible: false
        source: "../../PanelFiles.qml"
    }
    Connections {
        target: downloads.item
        ignoreUnknownSignals: true
        function onNotice(title, icon, art) { fileShelf?.download(title) }
    }
    Timer {
        id: expiry
        interval: 22000
        running: !!fileShelf?.recent?.fileUrl && !view.over && !deck.copying && !view.incoming
        onTriggered: fileShelf?.dismiss()
    }
    Connections {
        target: fileShelf
        function onRecentChanged() {
            if (fileShelf?.recent?.fileUrl) {
                context.saved = fileShelf.recent
                if (expiry.running) expiry.restart()
            }
        }
        function onArrived() { files.first = 0 }
        function onCountChanged() { allFiles.close(); menu.close() }
    }
    component Label: SaikoText {
        color: view.ink
        textRole: T1.action
        textFormat: Text.PlainText
        maximumLineCount: 1
        elide: Text.ElideMiddle
    }
    component Action: T.AbstractButton {
        id: button
        required property string glyph
        required property string hint
        width: 30
        height: 36
        anchors.verticalCenter: parent.verticalCenter
        hoverEnabled: true
        Accessible.name: hint
        Controls.ToolTip.text: hint
        // The last pointer position survives hiding the action during a drop.
        // Only offer the hint while the pointer is still on this surface.
        Controls.ToolTip.visible: visible && hover.hovered && hovered
            && !view.incoming && !fileShelf?.outgoing && !menu.visible
        Controls.ToolTip.delay: 650
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        contentItem: Item {
            Kirigami.Icon {
                width: 17; height: width
                anchors.centerIn: parent
                source: button.glyph
                roundToIconSize: false
                isMask: true
                animated: false
                color: view.ink
                opacity: button.hovered || button.visualFocus ? 1 : .72
                scale: button.down && view.motion ? .9 : 1
            }
        }
    }

    Item {
        id: context
        property var saved: ({})
        Component.onCompleted: if (fileShelf?.recent?.fileUrl) saved = fileShelf.recent
        readonly property int nextWidth: deck.sources.length>1 ? 35 : 0
        readonly property string title: view.timing ? (deck.remaining ? deck.timeText : (view.russian ? "Время вышло" : "Time is up"))
            : view.capturing ? (view.russian ? "Запись экрана" : "Recording")
            : view.transferring ? view.job.title
            : saved.kind === "clipboard" ? (view.russian ? "Изображение" : "Image") : (saved.fileLabel ?? "")
        readonly property int percent: view.job?.progress ?? -1
        readonly property string detail: view.timing
            ? (deck.paused ? (view.russian ? "Пауза" : "Paused") : (view.russian ? "Таймер" : "Timer"))
            : view.capturing ? "Spectacle"
            : view.transferring
            ? (view.russian ? "Загрузка" : "Transfer") + (percent >= 0 ? "  " + percent + "%" : "")
            : saved.kind === "clipboard" ? (view.russian ? "Из буфера" : "Clipboard")
            : saved.kind === "complete" ? (view.russian ? "Готово" : "Complete")
            : saved.kind === "download" ? (view.russian ? "Загружено" : "Downloaded")
            : (view.russian ? "Снимок" : "Screenshot")
        anchors.horizontalCenter: parent.horizontalCenter
        width: view.width-20
        height: 50
        y: 2 - 9 * (1-view.head)
        enabled: view.hasAction
        visible: opacity > 0
        opacity: Math.max(0, (Math.min(view.head,view.reveal)-.64)/.36) * (1-.45*view.offer)
        scale: .86 + .14 * view.head
        ShelfFile {
            id: recent
            visible: deck.active === "file"
            width: parent.width - 30 - context.nextWidth
            height: parent.height
            motion: view.motion
            fileUrl: context.saved.fileUrl ?? ""
            iconName: context.saved.fileIcon ?? ""
            thumbnail: !!context.saved.imageFile && view.hasAction
            label: context.title
            onActivated: fileShelf.pinRecent()
            onMenu: fileShelf.dismiss()
            onRemoveRequested: fileShelf.dismiss()
        }
        T.AbstractButton {
            visible: view.transferring || view.capturing || view.timing
            width: fields.width + fields.x
            height: parent.height
            enabled: !view.capturing
            hoverEnabled: true
            Accessible.name: context.title + " " + context.detail
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            onClicked: {
                if (view.timing) deck.toggle()
                else if (view.transferring) fileShelf.openFolder(view.job.folder)
            }
            Kirigami.Icon {
                x: 5; width: 24; height: width
                anchors.verticalCenter: parent.verticalCenter
                source: view.timing ? (deck.paused ? "media-playback-start-symbolic" : "chronometer-symbolic")
                    : view.capturing ? "media-record-symbolic" : "folder-download-symbolic"
                color: view.ink
                isMask: true
                roundToIconSize: false
            }
        }
        Column {
            id: fields
            x: 41
            width: parent.width - x - (view.transferring || view.capturing ? 4 : 30) - context.nextWidth
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1
            Label {
                width: parent.width
                text: context.title
                font.features: ({ "tnum": 1 })
                // A timer tick is a data change, not a new event.
                onTextChanged: if (view.motion && view.hasAction && !view.timing) pulse.start()
            }
            Connections {
                target: deck
                function onActiveChanged() {
                    if (view.motion && deck.active === "timer") pulse.start()
                }
            }
            // Share one small impulse across a burst. The newest title is
            // immediately actionable and never resets an in-flight offset.
            property real change: 0
            readonly property real yShift: 2 * change
            opacity: 1 - .18 * change
            transform: Translate { y: fields.yShift }
            SequentialAnimation {
                id: pulse
                NumberAnimation { target: fields; property: "change"; to: 1; duration: Math.round(view.duration * .23); easing.type: Easing.OutQuad }
                NumberAnimation { target: fields; property: "change"; to: 0; duration: Math.round(view.duration * .57); easing.type: Easing.OutCubic }
            }
            Label {
                width: parent.width
                text: context.detail
                opacity: .8
                textRole: T1.micro
                font.features: ({ "tnum": 1 })
            }
            Item {
                width: parent.width; height: 4
                visible: view.transferring && context.percent >= 0
                Rectangle {
                    anchors.bottom: parent.bottom
                    radius: 1; height: 2
                    color: view.ink
                    id: progress
                    readonly property real goal: parent.width * Math.max(0, context.percent)/100
                    width: goal
                    Behavior on width {
                        enabled: view.motion
                        onEnabledChanged: if (!enabled) progress.width = Qt.binding(() => progress.goal)
                        NumberAnimation { duration: Kirigami.Units.shortDuration }
                    }
                }
            }
        }
        Action {
            anchors.right: parent.right
            anchors.rightMargin: context.nextWidth
            visible: !view.transferring && !view.capturing
            glyph: view.timing ? (deck.remaining > 0 ? "media-playback-stop-symbolic" : "window-close-symbolic") : "list-add-symbolic"
            hint: view.timing ? (view.russian ? "Остановить" : "Stop timer")
                : view.russian ? "На полку" : "Keep on shelf"
            onClicked: view.timing ? deck.stop() : fileShelf.pinRecent()
        }
        T.AbstractButton {
            anchors.right: parent.right
            height: parent.height
            width: context.nextWidth
            visible: width > 0
            Accessible.name: view.russian ? "Следующее событие" : "Next event"
            onClicked: deck.cycle(1)
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            contentItem: Label {
                text: (deck.index+1) + "/" + deck.sources.length
                textRole: T1.caption
                font.features: ({ "tnum": 1 })
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                opacity: parent.down ? .62 : .9
            }
        }
        WheelHandler {
            enabled: deck.sources.length > 1
            onWheel: event => { deck.cycle(event.angleDelta.y > 0 ? -1 : 1); event.accepted = true }
        }
    }

    Item {
        id: strip
        anchors.horizontalCenter: parent.horizontalCenter
        y: 2 + 50 * view.head + 2.5 * view.offer
        width: Math.max(70,view.span - 14)
        height: 50
        opacity: Math.max(0, (Math.min(view.row,view.reveal)-.64)/.36)
        visible: opacity > 0
        enabled: view.hasTray
        scale: Math.min(1,view.reveal) * (.85 + .15 * view.row)
        Row {
            anchors.centerIn: parent
            spacing: 8
            opacity: view.incoming && !view.amount ? 1 : 0
            visible: opacity > 0
            Kirigami.Icon {
                source: "folder-download-symbolic"
                width: 20; height: width
                color: view.ink
                isMask: true
                roundToIconSize: false
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: view.russian ? "На полку" : "Drop here"
            }
        }
        // Each live item owns its position. A ListView with animated cell
        // widths can recycle an icon between two frames during insertion.
        Item {
            id: files
            anchors.horizontalCenter: parent.horizontalCenter
            width: view.width
            height: parent.height
            property int first: 0
            readonly property int capacity: Math.max(2, Math.floor((width-44)/40))
            readonly property int showing: Math.min(capacity, view.amount)
            readonly property int extra: Math.max(0, view.amount - showing)
            readonly property int moreWidth: extra ? 36 : 0
            readonly property int cell: Math.min(46, Math.floor((width-44-moreWidth) / Math.max(1,showing)))
            readonly property int lastStart: Math.max(0, view.amount-capacity)
            onLastStartChanged: first = Math.min(first, lastStart)
            function focusTile(index: int): void {
                const slot = tiles.itemAt(index)
                if (!slot) return
                first = Math.max(0, Math.min(lastStart, Math.min(index, Math.max(first, index-showing+1))))
                slot.focusFile()
            }
            WheelHandler {
                enabled: files.lastStart > 0
                onWheel: event => {
                    const step = Math.sign(event.angleDelta.y || event.angleDelta.x)
                    files.first = Math.max(0, Math.min(files.lastStart, files.first-step))
                    event.accepted = true
                }
            }
            Repeater {
                id: tiles
                model: fileShelf
                delegate: Item {
                    id: slot
                    required property int index
                    required property url fileUrl
                    required property string fileLabel
                    required property string fileIcon
                    required property bool imageFile
                    readonly property int position: index - files.first
                    readonly property bool single: view.amount === 1
                    readonly property int size: Math.min(34, files.cell-6)
                    readonly property bool onPage: position >= 0 && position < files.showing
                    property real fly: 0
                    property real startX: 0
                    property real startY: 0
                    property real center: targetCenter
                    readonly property real targetCenter: single ? 29 : Math.round((files.width-30-files.moreWidth)/2
                        + (position - (files.showing-1)/2) * files.cell)
                    property bool ready: false
                    property bool removing: false
                    function focusFile(): void { item.forceActiveFocus(Qt.TabFocusReason) }
                    function removeLink(): void {
                        if (removing) return
                        if (view.amount === 1) view.clearFiles()
                        else removing = true
                    }
                    // Repeater creates this delegate inside endInsertRows(),
                    // before countChanged. Resolve the first position and
                    // start the flight together, after the model settles.
                    Component.onCompleted: Qt.callLater(beginFlight)
                    function beginFlight(): void {
                        if (view.motion && onPage) {
                            const point = fileShelf.landing
                            startX = Math.min(single ? 32 : 9,Math.max(-13,point.x - center))
                            startY = Math.min(15,Math.max(-15,point.y - strip.y - 25))
                            fly = 1
                            arrival.start()
                        }
                        ready = true
                    }
                    Connections {
                        target: view
                        function onMotionChanged() {
                            if (view.motion) return
                            arrival.stop()
                            slot.fly = 0
                        }
                    }
                    Behavior on center {
                        enabled: slot.ready && view.motion
                        onEnabledChanged: if (!enabled) slot.center = Qt.binding(() => slot.targetCenter)
                        Shift {}
                    }
                    x: center - size/2
                    width: single ? Math.max(size,files.width - 55) : files.cell
                    height: files.height
                    visible: ready && onPage
                    enabled: !removing
                    opacity: removing ? 0 : 1
                    scale: removing ? .56 : 1
                    Behavior on opacity { enabled: view.motion; NumberAnimation { duration: Kirigami.Units.shortDuration } }
                    Behavior on scale { enabled: view.motion; NumberAnimation { duration: Kirigami.Units.shortDuration } }
                    SequentialAnimation {
                        id: arrival
                        PauseAnimation { duration: slot.single ? 0 : Math.round(view.duration*.25) }
                        Shift { target: slot; property: "fly"; to: 0; easing.type: Easing.OutBack; easing.overshoot: .85 }
                    }
                    Timer {
                        running: slot.removing
                        interval: view.motion ? Kirigami.Units.shortDuration : 0
                        onTriggered: fileShelf.removeFile(slot.fileUrl)
                    }
                    ShelfFile {
                        id: item
                        anchors.fill: parent
                        arrival: slot.fly
                        offsetX: slot.startX
                        offsetY: slot.startY
                        motion: view.motion
                        fileUrl: slot.fileUrl
                        label: slot.fileLabel
                        thumbnail: slot.imageFile && slot.onPage
                        iconName: slot.fileIcon
                        iconSize: slot.size
                        onActivated: fileShelf.openFolder(fileUrl)
                        onRemoveRequested: slot.removeLink()
                        onNavigate: direction => files.focusTile(slot.index + direction)
                        onMenu: {
                            menu.targetItem = slot
                            menu.height = menu.topPadding + menu.bottomPadding + menu.spacing
                                + menu.itemAt(0).implicitHeight + menu.itemAt(1).implicitHeight
                            menuAnchor.y = Math.round(strip.y+(strip.height-menu.height)/2)-1
                            menu.popup(menuAnchor, 0, 0)
                        }
                        Controls.ToolTip.visible: visible && !slot.single && hover.hovered && hovered
                            && !view.incoming && !fileShelf?.outgoing && !menu.visible && !allFiles.visible
                        Controls.ToolTip.text: slot.fileLabel
                        Controls.ToolTip.delay: 650
                        Label {
                            visible: slot.single
                            opacity: Math.max(0, 1-slot.fly*3)
                            anchors.verticalCenter: parent.verticalCenter
                            x: 42
                            width: Math.max(0, parent.width-x-5 - Math.max(0,slot.center-29))
                            text: slot.fileLabel
                        }
                    }
                }
            }
        }
        T.AbstractButton {
            id: more
            anchors.right: clear.left
            anchors.verticalCenter: parent.verticalCenter
            width: files.moreWidth
            height: 40
            visible: files.extra > 0
            enabled: !view.incoming && !fileShelf?.outgoing
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.name: (view.russian ? "Показать все файлы, " : "Show all files, ") + view.amount
            Controls.ToolTip.text: Accessible.name
            Controls.ToolTip.delay: 650
            Controls.ToolTip.visible: hovered && enabled && !allFiles.visible
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            onClicked: allFiles.showFiles()
            contentItem: Label {
                text: "+" + files.extra
                font.weight: T1.measurement.weight
                font.underline: more.visualFocus
                opacity: more.down ? .62 : more.hovered || more.visualFocus ? 1 : .86
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
        Action {
            id: clear
            anchors.right: parent.right
            visible: !!view.amount
            enabled: !view.incoming
            glyph: view.incoming ? "list-add-symbolic" : "window-close-symbolic"
            hint: view.amount === 1 ? (view.russian ? "Убрать с полки" : "Remove from shelf")
                : (view.russian ? "Очистить полку" : "Clear shelf")
            onClicked: view.clearFiles()
        }
    }
    Item {
        id: menuAnchor
        x: Math.round((view.width+view.span)/2)+9
        width: 1
        height: 1
    }
    Controls.Menu {
        id: menu
        parent: menuAnchor
        property var targetItem: null
        popupType: Controls.Popup.Window
        Controls.MenuItem {
            text: view.russian ? "Убрать с полки" : "Remove from shelf"
            icon.name: "window-close-symbolic"
            onTriggered: menu.targetItem?.removeLink()
        }
        Controls.MenuItem {
            text: view.russian ? "Очистить полку" : "Clear shelf"
            onTriggered: view.clearFiles()
        }
    }
    // Only the explicit popup receives menu keys. Neither the layer nor the
    // hidden aperture asks the compositor for keyboard focus.
    Controls.Menu {
        id: allFiles
        parent: menuAnchor
        popupType: Controls.Popup.Window
        width: Math.min(340, Math.max(220, implicitWidth))
        property var entries: []
        function showFiles(): void {
            if (!view.amount) return
            entries = Array.from({ length: tiles.count }, (_, i) => tiles.itemAt(i))
            const rows = Math.min(count, 9)
            if (!rows) return
            const extent = topPadding + bottomPadding + rows * itemAt(0).implicitHeight + (rows - 1) * spacing
            height = Math.min(extent, Math.max(72, Screen.height - 56))
            menuAnchor.y = Math.round(strip.y + (strip.height - height) / 2) - 1
            popup(menuAnchor, 0, 0)
            choose(files.first + files.showing < count ? files.first + files.showing : 0)
        }
        function choose(index: int): void {
            currentIndex = Math.max(0, Math.min(index, count - 1))
            itemAt(currentIndex)?.forceActiveFocus(Qt.TabFocusReason)
            if (contentItem instanceof ListView)
                contentItem.positionViewAtIndex(currentIndex, ListView.Contain)
        }
        onClosed: entries = []
        Instantiator {
            model: allFiles.entries
            delegate: Controls.MenuItem {
                required property var modelData
                text: (modelData?.fileLabel ?? "").replace(/&/g, "&&")
                icon.name: modelData?.fileIcon ?? ""
                onTriggered: if (modelData) fileShelf.openFolder(modelData.fileUrl)
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Delete) {
                        event.accepted = true
                        if (!event.isAutoRepeat && modelData) {
                            modelData.removeLink()
                            allFiles.close()
                        }
                        return
                    }
                    let to = allFiles.currentIndex
                    switch (event.key) {
                    case Qt.Key_Home: to = 0; break
                    case Qt.Key_End: to = allFiles.count - 1; break
                    case Qt.Key_PageUp: to -= 8; break
                    case Qt.Key_PageDown: to += 8; break
                    default: return
                    }
                    event.accepted = true
                    allFiles.choose(to)
                }
            }
            onObjectAdded: (index, item) => allFiles.insertItem(index, item)
            onObjectRemoved: (index, item) => allFiles.removeItem(item)
        }
    }
}
